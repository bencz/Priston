#pragma once

#include <cstdint>
#include <memory>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/shared/PassConstants.h"

namespace Priston::Render
{
// Volumetric sunlight (volumetric.frag): half-resolution in-scattering
// (RGBA16F, alpha the depth it was evaluated at) and the full-resolution
// scene with the light added.
class VulkanVolumetricLight
{
  public:
    ~VulkanVolumetricLight();
    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    // Returns the scene with the scattered light, or null when targets cannot be
    // allocated. Bound state is the caller's.
    Vulkan::Image *Apply(Vulkan::Device *device, Vulkan::Context *context, Vulkan::Image *scene, Vulkan::Image *depth,
        Vulkan::Image *const *cascades, int width, int height, VolumetricShaderConstants constants);
    bool Ready() const { return program_.Valid(); }
    std::uint64_t TargetTexels() const
    {
        return std::uint64_t(width_) * height_ + std::uint64_t((width_ + 1) / 2) * ((height_ + 1) / 2);
    }

  private:
    bool ResizeTargets(Vulkan::Device &device, int width, int height);
    void ReleaseTargets();

    int width_ = 0, height_ = 0;
    std::unique_ptr<Vulkan::Image> targets_[2];
    Vulkan::Program program_;
    VkSampler sampler_ = VK_NULL_HANDLE;
};
} // namespace Priston::Render
