#pragma once

#include <array>
#include <memory>
#include <vector>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/scene/RenderMesh.h"

namespace Priston::Render
{
class VulkanShadowMap
{
  public:
    ~VulkanShadowMap();

    // Each cascade owns a square map of its own size (at least 256).
    bool Initialize(Vulkan::Device *device, const std::array<int, kDirectionalShadowCascadeCount> &resolutions);
    bool Initialize(Vulkan::Device *device, int resolution)
    {
        return Initialize(device, {resolution, resolution, resolution});
    }
    void Shutdown();
    // Renders a cascade with context; EndCascades restores the context's
    // targets. Contexts recording in parallel may each render cascades.
    void BeginCascade(Vulkan::Context *context, unsigned int cascade);
    void EndCascades(Vulkan::Context *context);

    bool Ready() const { return ready_; }
    int Resolution(unsigned int cascade = 0) const
    {
        return cascade < kDirectionalShadowCascadeCount ? resolutions_[cascade] : 0;
    }
    float TexelSize(unsigned int cascade = 0) const
    {
        const int resolution = Resolution(cascade);
        return resolution > 0 ? 1.0f / static_cast<float>(resolution) : 0.0f;
    }
    Vulkan::Image *const *DepthViews() const { return views_.data(); }
    Vulkan::Image *const *DepthResources() const { return views_.data(); }
    // Copies one cascade's depth (rows as stored, square); stalls the GPU, for
    // tests and render evidence only.
    bool ReadDepth(Vulkan::Context *context, unsigned int cascade, std::vector<float> &depth, int &size) const;

  private:
    bool ready_ = false;
    std::array<int, kDirectionalShadowCascadeCount> resolutions_{};
    std::array<std::unique_ptr<Vulkan::Image>, kDirectionalShadowCascadeCount> depth_;
    std::array<Vulkan::Image *, kDirectionalShadowCascadeCount> views_{};
    // Per context slot: the targets its first BeginCascade replaced.
    std::array<bool, Vulkan::kMaxParallelContexts + 1> passActive_{};
    std::array<Vulkan::TargetState, Vulkan::kMaxParallelContexts + 1> saved_{};
};
} // namespace Priston::Render
