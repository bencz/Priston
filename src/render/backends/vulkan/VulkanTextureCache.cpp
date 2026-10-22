#include "render/backends/vulkan/VulkanTextureCache.h"

#include <algorithm>
#include <string>
#include <vector>

#include "core/diagnostics/Log.h"
#include "platform/FileSystem.h"
#include "render/shared/TexturePixels.h"

namespace Priston::Render
{
namespace
{
bool DecodeWorldImage(const char *path, DecodedImage *image)
{
    const std::string normalized = Priston::Platform::NormalizeAssetPath(path);
    return DecodeImageFile(normalized.c_str(), image);
}

VkFormat BlockVkFormat(BlockFormat format, bool srgb)
{
    switch(format)
    {
    case BlockFormat::BC4: return VK_FORMAT_BC4_UNORM_BLOCK;
    case BlockFormat::BC5: return VK_FORMAT_BC5_UNORM_BLOCK;
    default: return srgb ? VK_FORMAT_BC7_SRGB_BLOCK : VK_FORMAT_BC7_UNORM_BLOCK;
    }
}
} // namespace

VulkanTextureCache::~VulkanTextureCache()
{
    Clear();
}

void VulkanTextureCache::Clear()
{
    prepared_.Clear();
    ClearResidency();
}

Vulkan::Image *VulkanTextureCache::Upload(Vulkan::Device *device, const std::string &key, VkFormat format,
    const std::vector<Level> &levels, std::size_t residentBytes)
{
    if(!device || levels.empty())
        return nullptr;
    Vulkan::ImageDesc desc;
    desc.format = format;
    desc.width = static_cast<std::uint32_t>(levels.front().width);
    desc.height = static_cast<std::uint32_t>(levels.front().height);
    // A level whose size breaks the halving chain ends it.
    std::uint32_t mips = 0;
    for(const Level &level : levels)
    {
        if(static_cast<std::uint32_t>(level.width) != std::max(1u, desc.width >> mips) ||
            static_cast<std::uint32_t>(level.height) != std::max(1u, desc.height >> mips))
        {
            Log::getInstance()->output(LOG_ERROR, "Texture %s mip %u has size %dx%d; the chain ends there",
                key.c_str(), mips, level.width, level.height);
            break;
        }
        ++mips;
    }
    if(!mips)
        return nullptr;
    desc.mipLevels = mips;
    desc.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    auto image = device->CreateImage(desc, key.c_str());
    if(!image)
        return nullptr;
    Vulkan::Context &context = device->Immediate();
    for(std::uint32_t mip = 0; mip < mips; ++mip)
        context.UploadImage(*image, mip, 0, levels[mip].data, levels[mip].bytes);
    context.TransitionForSampling(*image);

    auto resource = std::make_shared<VulkanTextureResource>();
    resource->view = image.get();
    resource->image = std::move(image);
    resource->width = levels.front().width;
    resource->height = levels.front().height;
    resource->bytes = residentBytes;
    textures_[key] = resource;
    residentBytesDirty_ = true;
    pinnedTextures_[resource->view] = resource;
    return resource->view;
}

Vulkan::Image *VulkanTextureCache::UploadRgba(Vulkan::Device *device, const std::string &key,
    const std::vector<DecodedImage> &levels, bool srgb)
{
    if(levels.empty())
        return nullptr;
    std::vector<Level> uploads;
    uploads.reserve(levels.size());
    for(const DecodedImage &level : levels)
        uploads.push_back({level.width, level.height, level.rgba.data(), level.rgba.size()});
    return Upload(device, key, srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM, uploads,
        RgbaChainBytes(levels.front().width, levels.front().height));
}

Vulkan::Image *VulkanTextureCache::Load(Vulkan::Device *device, Vulkan::Context *,
    const Priston::Render::TextureReference *texture, const void *owner)
{
    if(!device || !texture || !texture->Name[0])
        return nullptr;
    const std::string key = LegacyTextureKey(texture);
    owners_[key].insert(owner);
    auto *legacyTexture = const_cast<Priston::Render::TextureReference *>(texture);
    const auto found = textures_.find(key);
    if(found != textures_.end())
    {
        // UI atlas helpers consume decoded dimensions on the smLib3d handle,
        // including cache hits from a different handle for the same image.
        legacyTexture->Width = found->second->width;
        legacyTexture->Height = found->second->height;
        return found->second->view;
    }
    if(failedTextures_.count(key))
        return nullptr;
    DecodedImage image;
    if(!DecodeWorldImage(texture->Name, &image))
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan texture load failed: %s", texture->Name);
        failedTextures_.insert(key);
        return nullptr;
    }
    const auto policy = PrepareWorldTexture(image, texture->NameA, false, DecodeWorldImage);
    if(!policy.valid)
    {
        failedTextures_.insert(key);
        return nullptr;
    }
    if(policy.rejectedOpacity)
        Log::getInstance()->output(LOG_ERROR, "Invalid world opacity image: %s", texture->NameA);
    std::vector<DecodedImage> levels;
    ForEachTextureMip(image, texture->Name, policy.authoredMips, false, DecodeWorldImage,
        [&](int, const DecodedImage &mip) { levels.push_back(mip); });
    Vulkan::Image *view = UploadRgba(device, key, levels, false);
    if(view)
    {
        legacyTexture->Width = image.width;
        legacyTexture->Height = image.height;
    }
    else
        failedTextures_.insert(key);
    return view;
}

Vulkan::Image *VulkanTextureCache::LoadAsset(Vulkan::Device *device, Vulkan::Context *,
    const smLib3d::Texture &texture, const std::filesystem::path &directory, AssetTextureUsage usage,
    const void *owner, std::shared_ptr<const AssetTicket> *pending)
{
    if(!device)
        return nullptr;
    const auto key = AssetTextureKey(texture, directory, usage);
    owners_[key].insert(owner);
    const auto found = textures_.find(key);
    if(found != textures_.end())
        return found->second->view;
    if(failedTextures_.count(key))
        return nullptr;
    if(usage != AssetTextureUsage::PristonColor)
    {
        auto ticket = prepared_.Request(key, texture, directory, usage, FormatSupport(device));
        if(pending)
            *pending = std::move(ticket);
        return nullptr;
    }
    std::vector<DecodedImage> levels;
    if(!DecodeAssetTexture(texture, directory, usage, levels))
    {
        failedTextures_.insert(key);
        return nullptr;
    }
    Vulkan::Image *view = UploadRgba(device, key, levels,
        usage == AssetTextureUsage::Source && texture.colorSpace == smLib3d::ColorSpace::Srgb);
    if(!view)
        failedTextures_.insert(key);
    return view;
}

const BlockFormatSupport &VulkanTextureCache::FormatSupport(Vulkan::Device *device)
{
    if(formatSupportChecked_ || !device)
        return formatSupport_;
    formatSupportChecked_ = true;
    const auto supports = [device](VkFormat format) {
        return device->FormatSupports(format,
            VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_FILTER_LINEAR_BIT |
                VK_FORMAT_FEATURE_2_TRANSFER_DST_BIT);
    };
    formatSupport_.bc4 = supports(VK_FORMAT_BC4_UNORM_BLOCK);
    formatSupport_.bc5 = supports(VK_FORMAT_BC5_UNORM_BLOCK);
    formatSupport_.bc7 = supports(VK_FORMAT_BC7_UNORM_BLOCK) && supports(VK_FORMAT_BC7_SRGB_BLOCK);
    return formatSupport_;
}

Vulkan::Image *VulkanTextureCache::UploadPrepared(Vulkan::Device *device, const std::string &key, bool ok,
    const EncodedTexture &texture)
{
    if(!ok || texture.levels.empty())
    {
        failedTextures_.insert(key);
        return nullptr;
    }
    const auto owners = owners_.find(key);
    if(!device || owners == owners_.end() || owners->second.empty())
        return nullptr;
    std::vector<Level> levels;
    levels.reserve(texture.levels.size());
    for(const auto &level : texture.levels)
        levels.push_back({level.width, level.height, level.bytes.data(), level.bytes.size()});
    const VkFormat format = texture.compressed ? BlockVkFormat(texture.format, texture.srgb) :
        texture.srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
    Vulkan::Image *view = Upload(device, key, format, levels, texture.Bytes());
    if(!view)
        failedTextures_.insert(key);
    return view;
}

void VulkanTextureCache::UploadPreparedTextures(Vulkan::Device *device, std::chrono::steady_clock::duration budget)
{
    prepared_.Deliver([&](const std::string &key, bool ok, const EncodedTexture &texture) {
        return UploadPrepared(device, key, ok, texture);
    }, budget);
}

void VulkanTextureCache::FinishPreparedTextures(Vulkan::Device *device)
{
    prepared_.Finish([&](const std::string &key, bool ok, const EncodedTexture &texture) {
        return UploadPrepared(device, key, ok, texture);
    });
}
} // namespace Priston::Render
