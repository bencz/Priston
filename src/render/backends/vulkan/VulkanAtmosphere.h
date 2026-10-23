#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/shared/PassConstants.h"

namespace Priston::Render
{
// The physical sky (atmosphere.frag): the transmittance and multiple
// scattering tables, rendered when the atmosphere changes, the sky view,
// rendered when its lights change, and the sky the stage shows with its
// clouds, an eighth of its texels each frame; all RGBA16F. The clouds' noise
// volume (RGBA8, wrapping) is generated and uploaded by the first update.
class VulkanAtmosphere
{
  public:
    ~VulkanAtmosphere();
    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    // Renders the tables these constants need (sizes are the passes' own) and
    // the sky's texels of this frame, leaving them sampled. Bound targets and
    // viewport are restored.
    bool Update(Vulkan::Context &context, const AtmosphereShaderConstants &constants, bool atmosphereChanged,
        bool skyViewChanged);
    bool Ready() const { return sky_.Valid(); }
    // The sky with its clouds (rgb) and their transmittance (a), in the sky
    // view's coordinates; linear filtering, wrapping in azimuth.
    Vulkan::Image *Sky() const { return targets_[3].get(); }
    VkSampler SkySampler() const { return wrapSampler_; }
    Vulkan::Image *CloudNoise() const { return noise_.get(); }
    VkSampler CloudNoiseSampler() const { return noiseSampler_; }

  private:
    std::unique_ptr<Vulkan::Image> targets_[4], noise_;
    Vulkan::Program transmittance_, multiple_, skyView_, sky_;
    VkSampler sampler_ = VK_NULL_HANDLE, wrapSampler_ = VK_NULL_HANDLE, noiseSampler_ = VK_NULL_HANDLE;
    bool tablesValid_ = false, noiseUploaded_ = false;
};
} // namespace Priston::Render
