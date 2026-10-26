#pragma once

#include <memory>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/scene/PointShadow.h"

namespace Priston::Render
{
// One depth array with a layer per lamp face, sampled by receivers. Faces are
// written only inside a pass.
class VulkanPointShadowAtlas
{
  public:
    static constexpr unsigned int kSliceCount = kPointShadowLightCount * kPointShadowFaceCount;

    ~VulkanPointShadowAtlas();

    bool Initialize(Vulkan::Device *device, int resolution);
    void Shutdown();
    void BeginPass(Vulkan::Context *context);
    // Binds and clears a face for its casters.
    void BeginFace(Vulkan::Context *context, unsigned int slot, unsigned int face);
    void EndPass(Vulkan::Context *context);

    bool Ready() const { return ready_; }
    int Resolution() const { return resolution_; }
    float TexelSize() const
    {
        return resolution_ > 0 ? 1.0f / static_cast<float>(resolution_) : 0.0f;
    }
    Vulkan::Image *View() const { return faces_.get(); }

  private:
    bool ready_ = false;
    int resolution_ = 0;
    bool passActive_ = false;
    std::unique_ptr<Vulkan::Image> faces_;
    Vulkan::TargetState saved_;
};
} // namespace Priston::Render
