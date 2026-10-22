#include "render/backends/vulkan/VulkanUiTextureCache.h"

#include "core/diagnostics/Log.h"

namespace Priston::Render
{
namespace
{
constexpr int kMaxUiTextureSize = 16384;
}

std::shared_ptr<Vulkan::Image> VulkanUiTextureCache::CreateImage(Vulkan::Device &device, const char *name,
    const unsigned char *rgba, int width, int height)
{
    if(!rgba || width <= 0 || height <= 0 || width > kMaxUiTextureSize || height > kMaxUiTextureSize)
        return {};
    Vulkan::ImageDesc desc;
    desc.width = static_cast<std::uint32_t>(width);
    desc.height = static_cast<std::uint32_t>(height);
    desc.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    std::shared_ptr<Vulkan::Image> image = device.CreateImage(desc, name);
    if(!image)
        return {};
    Vulkan::Context &context = device.Immediate();
    context.UploadImage(*image, 0, 0, rgba, static_cast<std::size_t>(width) * height * 4);
    context.TransitionForSampling(*image);
    return image;
}

const UiTexture *VulkanUiTextureCache::Upload(Vulkan::Device *device, const std::string &key,
    const unsigned char *rgba, int width, int height)
{
    if(!device)
        return nullptr;
    UiTexture entry;
    entry.image = CreateImage(*device, key.c_str(), rgba, width, height);
    if(!entry.image)
    {
        Log::getInstance()->output(LOG_ERROR, "UI texture create failed: %s", key.c_str());
        return nullptr;
    }
    entry.width = width;
    entry.height = height;
    textures_[key] = entry;
    return &textures_[key];
}

const UiTexture *VulkanUiTextureCache::Load(Vulkan::Device *device, const char *path)
{
    return LoadImage(path, [&](const std::string &k, const unsigned char *pixels, int w, int h) {
        return Upload(device, k, pixels, w, h);
    });
}

const UiTexture *VulkanUiTextureCache::LoadWithOpacity(Vulkan::Device *device, const char *path,
    const char *opacityPath)
{
    if(!device)
        return nullptr;
    return LoadOpacity(path, opacityPath, [&](const std::string &k, const unsigned char *pixels, int w, int h) {
        return Upload(device, k, pixels, w, h);
    });
}

const UiTexture *VulkanUiTextureCache::CreateFromRgba(Vulkan::Device *device, const char *key,
    const unsigned char *rgba, int width, int height)
{
    return LoadRgba(key, rgba, width, height, [&](const std::string &k, const unsigned char *pixels, int w, int h) {
        return Upload(device, k, pixels, w, h);
    });
}

bool VulkanUiTextureCache::UpdateFromRgba(Vulkan::Device *device, Vulkan::Context *context, UiTexture *texture,
    const unsigned char *rgba, int width, int height)
{
    if(!device || !context || !texture || !rgba || width <= 0 || height <= 0)
        return false;
    if(texture->image && texture->width == width && texture->height == height)
    {
        context->UploadImage(*texture->image, 0, 0, rgba, static_cast<std::size_t>(width) * height * 4);
        context->TransitionForSampling(*texture->image);
        return true;
    }
    auto image = CreateImage(*device, "ui texture", rgba, width, height);
    if(!image)
        return false;
    texture->image = std::move(image);
    texture->width = width;
    texture->height = height;
    return true;
}

void VulkanUiTextureCache::Clear()
{
    textures_.clear();
}
} // namespace Priston::Render
