#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/shared/Clouds.h"
#include "render/shared/PassConstants.h"

namespace Priston::Render
{
// The physical sky (atmosphere.frag): the transmittance and multiple
// scattering tables, rendered when the atmosphere changes, the sky view,
// rendered when its lights change, and the clouds in front of it, a quarter
// of their texels each frame merged into the other of two images, at the size
// of the clouds' quality; all RGBA16F. The clouds' noise volume (RGBA16F,
// wrapping) is generated and uploaded by the first update. With the clouds,
// their shadow map renders on every frame the surfaces read it.
class VulkanAtmosphere
{
  public:
    ~VulkanAtmosphere();
    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    // Renders the tables these constants need (sizes are the passes' own) and,
    // unless renderClouds is false, the clouds' texels of this frame at
    // cloudSize (a new sky, constants.cloudOffset[3] one, marches all four
    // phases) and, while the surfaces read it (renderShadow), the clouds'
    // shadow, leaving them sampled. Bound targets and viewport are restored.
    bool Update(Vulkan::Context &context, const AtmosphereShaderConstants &constants, bool atmosphereChanged,
        bool skyViewChanged, bool renderClouds, bool renderShadow, CloudImageExtent cloudSize);
    bool Ready() const { return clouds_.Valid(); }
    // The sky's radiance by direction (sky-view coordinates, wrapping in
    // azimuth) and the clouds' light (rgb) and transmittance (a) over the upper
    // hemisphere (AtmosphereCloudsUv, wrapping in azimuth); linear filtering.
    Vulkan::Image *SkyView() const { return targets_[2].get(); }
    Vulkan::Image *Clouds() const { return targets_[3 + current_].get(); }
    // The clouds' transmittance to the ground around the camera (R8).
    Vulkan::Image *CloudShadow() const { return targets_[5].get(); }
    VkSampler SkySampler() const { return wrapSampler_; }
    Vulkan::Image *CloudNoise() const { return noise_.get(); }
    VkSampler CloudNoiseSampler() const { return noiseSampler_; }

  private:
    // The cloud images (3, 4 and the march's 6) at a new size; false when an image cannot be created.
    bool ResizeClouds(Vulkan::Context &context, CloudImageExtent size);

    // 0 transmittance, 1 multiple scattering, 2 sky view, 3 and 4 the clouds
    // (alternating), 5 their shadow map, 6 the march's texels of the frame
    // (half the clouds' width and height).
    std::unique_ptr<Vulkan::Image> targets_[7], noise_, coverage_;
    Vulkan::Program transmittance_, multiple_, skyView_, clouds_, cloudMerge_, cloudShadow_;
    Vulkan::Device *device_ = nullptr;
    unsigned int current_ = 0;
    VkSampler sampler_ = VK_NULL_HANDLE, wrapSampler_ = VK_NULL_HANDLE, noiseSampler_ = VK_NULL_HANDLE;
    bool tablesValid_ = false, noiseUploaded_ = false;
};
} // namespace Priston::Render
