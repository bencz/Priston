#pragma once

#include "render/backends/vulkan/VulkanMesh.h"
#include "render/backends/vulkan/VulkanSkinnedGeometry.h"
#include "render/backends/vulkan/VulkanTextureCache.h"

namespace Priston::Render
{
struct VulkanResourceBackend
{
    using Device = Vulkan::Device;
    using Context = Vulkan::Context;
    using Mesh = VulkanMesh;
    using SkinnedGeometry = VulkanSkinnedGeometry;
    using TextureCache = VulkanTextureCache;
    using TextureHandle = Vulkan::Image *;
    using BufferHandle = VkBuffer;
    static constexpr const char *Name = "Vulkan";
    static TextureHandle LoadTexture(Device *device, Context *context, TextureCache *cache,
                                     const Priston::Render::TextureReference *texture, const void *owner)
    {
        return cache->Load(device, context, texture, owner);
    }
    static std::shared_ptr<SkinnedGeometry> UploadSkinned(Device *device, const std::vector<SkinnedVertex> &vertices,
                                                          const std::vector<unsigned int> &indices);
};
} // namespace Priston::Render
