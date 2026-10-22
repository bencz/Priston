#pragma once

#include <cstdint>
#include <memory>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/shared/PassConstants.h"

namespace Priston::Render
{
// Temporal antialiasing resolve (temporal.frag): two full-resolution RGBA16F
// histories, the one written this frame becomes the composition's scene.
class VulkanTemporalAntialiasing
{
  public:
    ~VulkanTemporalAntialiasing();
    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    // Blends the resolved scene into the history; returns the new history, or
    // null when targets cannot be allocated. Bound state is the caller's.
    Vulkan::Image *Resolve(Vulkan::Device *device, Vulkan::Context *context, Vulkan::Image *scene,
        Vulkan::Image *motion, Vulkan::Image *depth, int width, int height, const TemporalShaderConstants &constants);
    bool Ready() const { return program_.Valid(); }
    // The latest resolved history: the previous frame until this frame resolves.
    Vulkan::Image *HistoryView() const { return histories_[read_].get(); }
    int Width() const { return width_; }
    int Height() const { return height_; }
    std::uint64_t TargetTexels() const { return std::uint64_t(width_) * height_ * 2; }

  private:
    bool ResizeTargets(Vulkan::Device &device, int width, int height);
    void ReleaseTargets();

    int width_ = 0, height_ = 0;
    int read_ = 0;
    std::unique_ptr<Vulkan::Image> histories_[2];
    Vulkan::Program program_;
    VkSampler sampler_ = VK_NULL_HANDLE;
};
} // namespace Priston::Render
