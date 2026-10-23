#pragma once

#include <cstdint>
#include <memory>

#include "render/backends/vulkan/VulkanCore.h"

namespace Priston::Render
{
// Single-sample camera depth of the opaque scene (D32) and, for temporal
// antialiasing, the screen motion of its surfaces (RG16F, target UV,
// current minus previous). Targets follow the scene size at first use.
class VulkanCameraDepth
{
  public:
    ~VulkanCameraDepth();
    void Shutdown();
    // Saves the bound targets and viewport, then binds and clears the depth
    // (and the motion target when motion is set) of a width x height scene.
    bool Begin(Vulkan::Device *device, Vulkan::Context *context, int width, int height, bool motion);
    // Allocates the targets Begin binds, ahead of recording it elsewhere.
    bool Prepare(Vulkan::Device &device, int width, int height, bool motion)
    {
        return ResizeTargets(device, width, height, motion);
    }
    void End(Vulkan::Context *context);
    Vulkan::Image *DepthView() const { return depth_.get(); }
    Vulkan::Image *MotionView() const { return motion_.get(); }
    int Width() const { return width_; }
    int Height() const { return height_; }
    std::uint64_t TargetTexels() const { return std::uint64_t(width_) * height_ * (motion_ ? 2 : 1); }

  private:
    bool ResizeTargets(Vulkan::Device &device, int width, int height, bool motion);
    void ReleaseTargets();

    int width_ = 0, height_ = 0;
    bool passActive_ = false;
    std::unique_ptr<Vulkan::Image> depth_, motion_;
    Vulkan::TargetState saved_;
};
} // namespace Priston::Render
