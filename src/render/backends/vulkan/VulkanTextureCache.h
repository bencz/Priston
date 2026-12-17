#pragma once

#include <chrono>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>

#include "assets/textures/ImageDecode.h"
#include "render/backends/vulkan/VulkanCore.h"
#include "render/materials/EffectMaterials.h"
#include "render/materials/MaterialDescriptor.h"
#include "render/shared/AssetTexturePreparation.h"
#include "render/shared/TextureResidency.h"
#include <smLib3d/Asset.h>

namespace Priston::Render
{
struct VulkanTextureResource
{
    VulkanTextureResource() = default;
    VulkanTextureResource(const VulkanTextureResource &) = delete;
    VulkanTextureResource &operator=(const VulkanTextureResource &) = delete;
    std::unique_ptr<Vulkan::Image> image;
    Vulkan::Image *view = nullptr;
    int width = 0;
    int height = 0;
    std::size_t bytes = 0;
};

class VulkanTextureCache : public TextureResidency<VulkanTextureResource, Vulkan::Image *, &VulkanTextureResource::view>
{
  public:
    VulkanTextureCache() = default;
    ~VulkanTextureCache();

    Vulkan::Image *Load(Vulkan::Device *device, Vulkan::Context *context, const Priston::Render::TextureReference *texture,
        const void *owner = nullptr);
    using AssetTicket = AssetTextureTicket<Vulkan::Image *>;
    // Every usage is prepared on worker threads (Priston color as its cached RGBA8
    // chain): the first request returns null and, through pending, a ticket that
    // UploadPreparedTextures completes on the render thread.
    Vulkan::Image *LoadAsset(Vulkan::Device *device, Vulkan::Context *context, const smLib3d::Texture &texture,
        const std::filesystem::path &directory, AssetTextureUsage usage = AssetTextureUsage::Source,
        const void *owner = nullptr, std::shared_ptr<const AssetTicket> *pending = nullptr);
    void UploadPreparedTextures(Vulkan::Device *device, std::chrono::steady_clock::duration budget);
    // Blocks until every requested asset texture is resident or failed.
    void FinishPreparedTextures(Vulkan::Device *device);
    bool PreparingTextures() const { return !prepared_.Empty(); }
    Vulkan::Image *LoadLinear(Vulkan::Device *device, Vulkan::Context *context,
        const Priston::Render::TextureReference *texture, const void *owner = nullptr)
    {
        return Load(device, context, texture, owner);
    }
    void Clear();

  private:
    struct Level
    {
        int width, height;
        const void *data;
        std::size_t bytes;
    };
    Vulkan::Image *Upload(Vulkan::Device *device, const std::string &key, VkFormat format,
        const std::vector<Level> &levels, std::size_t residentBytes);
    Vulkan::Image *UploadRgba(Vulkan::Device *device, const std::string &key, const std::vector<DecodedImage> &levels,
        bool srgb);
    Vulkan::Image *UploadPrepared(Vulkan::Device *device, const std::string &key, bool ok, const EncodedTexture &texture);
    const BlockFormatSupport &FormatSupport(Vulkan::Device *device);

    bool formatSupportChecked_ = false;
    BlockFormatSupport formatSupport_;
    PreparedAssetTextures<Vulkan::Image *> prepared_;
};
} // namespace Priston::Render
