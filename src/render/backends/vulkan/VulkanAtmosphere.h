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
// rendered when its lights change, and the clouds in front of it, a sixteenth
// of their texels each frame into the other of two images; all RGBA16F. The
// clouds' noise volume (RGBA8, wrapping) is generated and uploaded by the
// first update. With the clouds, their shadow map renders every frame.
class VulkanAtmosphere
{
  public:
    ~VulkanAtmosphere();
    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    // Renders the tables these constants need (sizes are the passes' own) and,
    // unless renderClouds is false, the clouds' texels of this frame, leaving
    // them sampled. Bound targets and viewport are restored.
    bool Update(Vulkan::Context &context, const AtmosphereShaderConstants &constants, bool atmosphereChanged,
        bool skyViewChanged, bool renderClouds);
    bool Ready() const { return clouds_.Valid(); }
    // The sky's radiance by direction (sky-view coordinates, wrapping in
    // azimuth) and the clouds' light (rgb) and transmittance (a) over the upper
    // hemisphere (AtmosphereCloudsUv); linear filtering.
    Vulkan::Image *SkyView() const { return targets_[2].get(); }
    Vulkan::Image *Clouds() const { return targets_[3 + current_].get(); }
    // The clouds' transmittance to the ground around the camera (R8).
    Vulkan::Image *CloudShadow() const { return targets_[5].get(); }
    VkSampler SkySampler() const { return wrapSampler_; }
    Vulkan::Image *CloudNoise() const { return noise_.get(); }
    VkSampler CloudNoiseSampler() const { return noiseSampler_; }

  private:
    // 0 transmittance, 1 multiple scattering, 2 sky view, 3 and 4 the clouds
    // (alternating), 5 their shadow map, 6 the march's texels of the frame.
    std::unique_ptr<Vulkan::Image> targets_[7], noise_;
    Vulkan::Program transmittance_, multiple_, skyView_, clouds_, cloudMerge_, cloudShadow_;
    unsigned int current_ = 0;
    VkSampler sampler_ = VK_NULL_HANDLE, wrapSampler_ = VK_NULL_HANDLE, noiseSampler_ = VK_NULL_HANDLE;
    bool tablesValid_ = false, noiseUploaded_ = false;
};
} // namespace Priston::Render
