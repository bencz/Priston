#pragma once

#include <vector>

#include "presentation/ui/UiDrawList.h"
#include "render/backends/vulkan/VulkanUiTextureCache.h"
#include "render/shared/PassConstants.h"
#include "render/shared/StreamDrawStatistics.h"

namespace Priston::Render
{
// Screen-space 2D quad renderer for the HUD/UI. Draws alpha-blended textured (or
// solid-colour) quads in pixel coordinates with depth off. Quads are batched by
// texture and flushed on texture change / End. Each flush restores its whole
// pipeline state, so other renderers may use the context between draws.
class VulkanUiRenderer
{
  public:
    VulkanUiRenderer() = default;
    ~VulkanUiRenderer();

    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    void ResetStatistics() { statistics_ = {}; }
    const StreamDrawStatistics &Statistics() const { return statistics_; }

    // Begin a UI pass over the bound target, in pixels of a width x height target.
    // linearOutput: the pass draws inside the linear HDR scene, not over the
    // presented image.
    void Begin(Vulkan::Context *context, int width, int height, bool linearOutput = false);
    void SetBlendMode(UiBlendMode mode);
    void SetDepthMode(UiDepthMode mode);
    void SetAlphaRef(float alphaRef);
    void SetSamplingMode(UiSamplingMode mode);
    void SetAddressMode(UiAddressMode addressU, UiAddressMode addressV);
    // Append one quad. 'texture' null (or without an image) = solid-colour (the
    // tint only). Quads sharing a texture are coalesced into a single draw.
    void DrawQuad(const UiRect &dst, float u0, float v0, float u1, float v1, unsigned int rgba,
        const UiTexture *texture, float additive = 0.0f);
    void DrawTriangles(const UiSpriteVertex *vertices, size_t count, const UiTexture *texture);
    void End(Vulkan::Context *context);

  private:
    void Flush();
    void Batch(Vulkan::Image *image);

    StreamDrawStatistics statistics_{};
    Vulkan::Device *device_ = nullptr;
    Vulkan::Program program_;
    VkSampler samplers_[2][3][3]{};
    Vulkan::Context *activeContext_ = nullptr;
    Vulkan::Image *batchImage_ = nullptr;
    UiBlendMode blendMode_ = UiBlendMode::Alpha;
    UiDepthMode depthMode_ = UiDepthMode::Off;
    float alphaRef_ = 0.0f;
    UiSamplingMode samplingMode_ = UiSamplingMode::Point;
    UiAddressMode addressU_ = UiAddressMode::Clamp;
    UiAddressMode addressV_ = UiAddressMode::Clamp;
    bool linearOutput_ = false;
    std::vector<UiSpriteVertex> vertices_;
    int width_ = 0;
    int height_ = 0;
};
} // namespace Priston::Render
