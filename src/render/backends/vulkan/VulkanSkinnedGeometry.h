#pragma once

#include "render/backends/vulkan/VulkanCore.h"

namespace Priston::Render
{
// Immutable GPU generation. Frame leases are released before device teardown.
struct VulkanSkinnedGeometry
{
    explicit VulkanSkinnedGeometry(Vulkan::Device &deviceValue) : device(&deviceValue) {}
    VulkanSkinnedGeometry(const VulkanSkinnedGeometry &) = delete;
    VulkanSkinnedGeometry &operator=(const VulkanSkinnedGeometry &) = delete;
    ~VulkanSkinnedGeometry()
    {
        device->DestroyBuffer(vertexStorage);
        device->DestroyBuffer(indexStorage);
    }
    Vulkan::Device *device;
    Vulkan::Buffer vertexStorage, indexStorage;
    VkBuffer vertexBuffer = VK_NULL_HANDLE;
    VkBuffer indexBuffer = VK_NULL_HANDLE;
};
} // namespace Priston::Render
