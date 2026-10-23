#pragma once

#include <cstdint>
#include <memory>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/shared/PassConstants.h"

namespace Priston::Render
{
// Volumetric light (volumetric.frag) in a froxel grid of RGBA16F volumes:
// this frame's scattering, the resolved history (two, alternating) and the
// integrated light, a column-sized target the grid passes render into and the
// full-resolution scene with the light added.
class VulkanVolumetricLight
{
  public:
    ~VulkanVolumetricLight();
    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    // Returns the scene with the scattered light, or null when targets cannot be
    // allocated. pointShadows: the composed lamp shadow faces, null without
    // lamp shadows. Bound state is the caller's.
    Vulkan::Image *Apply(Vulkan::Device *device, Vulkan::Context *context, Vulkan::Image *scene, Vulkan::Image *depth,
        Vulkan::Image *const *cascades, Vulkan::Image *pointShadows, int width, int height,
        VolumetricShaderConstants constants);
    bool Ready() const { return composite_.Valid() && scatter_.Valid() && resolve_.Valid(); }
    std::uint64_t TargetTexels() const
    {
        return std::uint64_t(width_) * height_ + 4 * std::uint64_t(columns_) * rows_ * slices_;
    }

  private:
    bool ResizeTargets(Vulkan::Device &device, int width, int height, unsigned int columns, unsigned int rows,
        unsigned int slices);
    void ReleaseTargets();

    int width_ = 0, height_ = 0;
    unsigned int columns_ = 0, rows_ = 0, slices_ = 0;
    std::unique_ptr<Vulkan::Image> scene_, columnTarget_, scattering_, history_[2], integrated_;
    unsigned int historyRead_ = 0;
    bool historyValid_ = false;
    Vulkan::Program scatter_, resolve_, composite_;
    VkSampler point_ = VK_NULL_HANDLE, linear_ = VK_NULL_HANDLE;
};
} // namespace Priston::Render
