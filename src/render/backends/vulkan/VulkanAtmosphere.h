#pragma once

#include <memory>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/shared/PassConstants.h"

namespace Priston::Render
{
// The physical sky's lookup tables (atmosphere.frag), RGBA16F: transmittance
// and multiple scattering, rendered when the atmosphere changes, and the sky
// view, rendered when its lights change.
class VulkanAtmosphere
{
  public:
    ~VulkanAtmosphere();
    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    // Renders the tables for these constants (the sky view's size; the passes
    // set their own), leaving them sampled. Bound targets and viewport are
    // restored.
    bool Update(Vulkan::Context &context, const AtmosphereShaderConstants &constants, bool atmosphereChanged);
    bool Ready() const { return skyView_.Valid(); }
    Vulkan::Image *SkyView() const { return targets_[2].get(); }
    // Linear filtering, wrapping in azimuth.
    VkSampler SkyViewSampler() const { return skyViewSampler_; }

  private:
    std::unique_ptr<Vulkan::Image> targets_[3];
    Vulkan::Program transmittance_, multiple_, skyView_;
    VkSampler sampler_ = VK_NULL_HANDLE, skyViewSampler_ = VK_NULL_HANDLE;
    bool tablesValid_ = false;
};
} // namespace Priston::Render
