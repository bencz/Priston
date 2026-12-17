#pragma once

#include <memory>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/shared/EnvironmentProbe.h"

namespace Priston::Render
{
// Image-based lighting resources of one render system: the captured backdrop
// (linear half-float cube with a full mip chain), its GGX-prefiltered specular cube, the
// diffuse irradiance cube (alpha = mean backdrop luminance) and the split-sum
// environment BRDF table.
class VulkanEnvironmentProbe
{
  public:
    VulkanEnvironmentProbe() = default;
    VulkanEnvironmentProbe(const VulkanEnvironmentProbe &) = delete;
    VulkanEnvironmentProbe &operator=(const VulkanEnvironmentProbe &) = delete;
    ~VulkanEnvironmentProbe() { Shutdown(); }

    // depth adds a depth buffer to the capture, for world geometry (local
    // reflection probes); backdrops draw without one, in submission order.
    bool Initialize(Vulkan::Device *device, bool depth = false);
    void Shutdown();
    bool Ready() const { return program_.Valid(); }
    // Saves the viewport and scissor that Filter restores.
    void BeginCapture(Vulkan::Context *context);
    // Binds one face of the capture cube, cleared to the color, as the only target.
    void BeginFace(Vulkan::Context *context, unsigned face, const float clearColor[4]);
    // Builds the capture mips and filters them into the specular and irradiance cubes.
    void Filter(Vulkan::Context *context);
    // The same filter in kFilterSteps steps, one a frame: the capture's mips and the first specular level, each
    // further level, then the irradiance. True after the last.
    static constexpr unsigned kFilterSteps = kEnvironmentSpecularMips + 1;
    bool FilterStep(Vulkan::Context *context, unsigned step);
    // Ends a capture that does not filter yet (one face of an amortized capture).
    void EndCapture(Vulkan::Context *context);

    Vulkan::Image *Specular() const { return specular_.get(); }
    Vulkan::Image *Irradiance() const { return irradiance_.get(); }
    Vulkan::Image *Brdf() const { return brdf_.get(); }
    VkSampler Sampler() const { return sampler_; }

  private:
    std::unique_ptr<Vulkan::Image> CreateCube(Vulkan::Device &device, int size, unsigned mips, const char *name);
    void Pass(Vulkan::Context &context, Vulkan::Image &target, unsigned mip, int size, unsigned face,
        float roughness, float pass);

    std::unique_ptr<Vulkan::Image> capture_, specular_, irradiance_, brdf_, depth_;
    VkSampler sampler_ = VK_NULL_HANDLE;
    Vulkan::Program program_;
    unsigned captureMips_ = 0;
    Vulkan::TargetState saved_;
};
} // namespace Priston::Render
