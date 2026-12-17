#pragma once

#include <cstdint>
#include <memory>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/shared/PassConstants.h"

namespace Priston::Render
{
// Depth of field (depth_of_field.frag): the half-resolution copy, tile and
// neighbourhood maxima (RG16F), background and foreground layers (half
// resolution) and the full-resolution result, all RGBA16F unless noted.
class VulkanDepthOfField
{
  public:
    ~VulkanDepthOfField();
    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    // Returns color focused by the camera depth, or null when targets cannot
    // be allocated. Bound state is the caller's.
    Vulkan::Image *Apply(Vulkan::Device *device, Vulkan::Context *context, Vulkan::Image *color, Vulkan::Image *depth,
        int width, int height, int tileSize, DepthOfFieldShaderConstants constants);
    bool Ready() const { return programs_[0].Valid(); }
    std::uint64_t TargetTexels() const;

  private:
    // The passes, and the targets of all but the last, which blends into the color.
    static constexpr unsigned int kPasses = 6, kTargets = kPasses - 1;
    bool CreatePrograms(Vulkan::Device &device);
    bool ResizeTargets(Vulkan::Device &device, int width, int height, int tileSize);
    void ReleaseTargets();

    int width_ = 0, height_ = 0, tileSize_ = 0;
    int sizes_[kTargets][2] = {};
    std::unique_ptr<Vulkan::Image> targets_[kTargets];
    // BuildDepthOfFieldSpiral, RGBA32F.
    std::unique_ptr<Vulkan::Image> spiral_;
    // One program per pass (depth_of_field.frag's PRISTON_DOF_PASS).
    Vulkan::Program programs_[kPasses];
    VkSampler sampler_ = VK_NULL_HANDLE;
};
} // namespace Priston::Render
