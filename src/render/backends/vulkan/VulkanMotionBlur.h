#pragma once

#include <cstdint>
#include <memory>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/shared/PassConstants.h"

namespace Priston::Render
{
// Velocity motion blur (motion_blur.frag): per-pixel blur vector and view
// depth (RGBA16F), row maxima (RG16F, one texel per tile column and pixel
// row), tile and neighbourhood maxima (RG16F, one texel per tile) and the
// full-resolution RGBA16F result.
class VulkanMotionBlur
{
  public:
    ~VulkanMotionBlur();
    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    // Blurs color by the camera depth's motion; returns the result, or null
    // when targets cannot be allocated. Bound state is the caller's.
    Vulkan::Image *Apply(Vulkan::Device *device, Vulkan::Context *context, Vulkan::Image *color, Vulkan::Image *motion,
        Vulkan::Image *depth, int width, int height, int tileSize, MotionBlurShaderConstants constants);
    bool Ready() const { return programs_[0].Valid(); }
    std::uint64_t TargetTexels() const
    {
        return std::uint64_t(width_) * height_ * 2 + std::uint64_t(tileWidth_) * height_ +
            std::uint64_t(tileWidth_) * tileHeight_ * 2;
    }

  private:
    static constexpr unsigned int kPasses = 5;
    bool ResizeTargets(Vulkan::Device &device, int width, int height, int tileSize);
    void ReleaseTargets();

    int width_ = 0, height_ = 0, tileSize_ = 0, tileWidth_ = 0, tileHeight_ = 0;
    std::unique_ptr<Vulkan::Image> targets_[kPasses];
    // One program per pass (motion_blur.frag's PRISTON_BLUR_PASS).
    Vulkan::Program programs_[kPasses];
    VkSampler sampler_ = VK_NULL_HANDLE;
};
} // namespace Priston::Render
