#pragma once

#include <memory>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/scene/PointShadow.h"

namespace Priston::Render
{
// Two depth arrays with one layer per light face: static stage depth and the
// composed maps sampled by receivers. Faces are written only inside a pass.
class VulkanPointShadowAtlas
{
  public:
    static constexpr unsigned int kSliceCount = kPointShadowLightCount * kPointShadowFaceCount;

    ~VulkanPointShadowAtlas();

    bool Initialize(Vulkan::Device *device, int resolution);
    void Shutdown();
    void BeginPass(Vulkan::Context *context);
    // Binds and clears the static face for stage casters.
    void BeginStaticFace(Vulkan::Context *context, unsigned int slot, unsigned int face);
    void CopyStaticFace(Vulkan::Context *context, unsigned int slot, unsigned int face);
    // Rewrites static depth into the composed face inside an NDC rectangle.
    // Binds its own pipeline state; stage-renderer passes must not span it.
    void RestoreStaticRect(Vulkan::Context *context, unsigned int slot, unsigned int face, const PointShadowRect &rect);
    void BindComposedFace(Vulkan::Context *context, unsigned int slot, unsigned int face);
    void EndPass(Vulkan::Context *context);

    bool Ready() const { return ready_; }
    int Resolution() const { return resolution_; }
    float TexelSize() const
    {
        return resolution_ > 0 ? 1.0f / static_cast<float>(resolution_) : 0.0f;
    }
    Vulkan::Image *View() const { return layers_[Composed].get(); }
    Vulkan::Image *StaticView() const { return layers_[Static].get(); }

  private:
    enum Layer { Composed, Static, LayerCount };

    bool ready_ = false;
    int resolution_ = 0;
    bool passActive_ = false;
    std::unique_ptr<Vulkan::Image> layers_[LayerCount];
    Vulkan::Program restore_;
    Vulkan::TargetState saved_;
};
} // namespace Priston::Render
