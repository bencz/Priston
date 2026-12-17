#pragma once

#include <cstdint>
#include <memory>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/backends/vulkan/VulkanRayScene.h"
#include "render/shared/PassConstants.h"

namespace Priston::Render
{
// Screen-space ambient occlusion and contact shadows of the camera depth, or
// occlusion traced against the frame's ray scene, and the indirect light of the
// occluding surfaces: half-resolution RGBA16F targets (raw and filtered
// occlusion, raw and filtered indirect light), allocated at first use.
class VulkanAmbientOcclusion
{
  public:
    ~VulkanAmbientOcclusion();
    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    // Evaluates and filters the occlusion of a width x height camera depth,
    // tracing rays when rayScene holds this frame's scene, and the indirect
    // light from previousScene where the constants enable it. Bound targets
    // and viewport are restored.
    bool Resolve(Vulkan::Device *device, Vulkan::Context *context, Vulkan::Image *depth, int width, int height,
        const AmbientOcclusionShaderConstants &constants, Vulkan::Image *previousScene,
        VulkanRayScene *rayScene = nullptr);
    // Allocates the targets Resolve renders, ahead of recording it elsewhere.
    bool Prepare(Vulkan::Device &device, int width, int height) { return Ready() && ResizeTargets(device, width, height); }
    bool RayTracingReady() const { return occlusionRay_.Valid(); }
    bool Ready() const { return occlusion_.Valid(); }
    // Filtered result (x ambient visibility, y sun visibility, z camera distance).
    Vulkan::Image *View() const { return targets_[1].get(); }
    // Filtered indirect light (rgb).
    Vulkan::Image *IndirectView() const { return targets_[3].get(); }
    std::uint64_t TargetTexels() const { return std::uint64_t(halfWidth_) * halfHeight_ * 4; }

  private:
    bool ResizeTargets(Vulkan::Device &device, int width, int height);
    void ReleaseTargets();
    // indirect null renders the occlusion alone.
    void DrawPass(Vulkan::Context &context, const Vulkan::Program &program, Vulkan::Image &occlusion,
        Vulkan::Image *indirect, Vulkan::Image *source, Vulkan::Image *second);

    int halfWidth_ = 0, halfHeight_ = 0;
    // Raw, filtered, raw indirect, filtered indirect, and the rows' pass of each.
    std::unique_ptr<Vulkan::Image> targets_[6];
    // The Indirect programs also gather and filter the indirect light; the
    // traced program always does.
    Vulkan::Program occlusion_, occlusionIndirect_, occlusionRay_, filter_, filterIndirect_, filterRows_,
        filterRowsIndirect_;
};
} // namespace Priston::Render
