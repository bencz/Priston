#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/passes/FilterEffectSettings.h"
#include "render/profiling/GpuFrameProfiler.h"
#include "render/shared/HdrComposition.h"

namespace Priston::Render
{
// Anti-aliasing of the composed world view before its overlays.
enum class PostAntiAliasing
{
    Off,
    Fxaa,
    Smaa
};

class VulkanFilterEffect
{
  public:
    VulkanFilterEffect() = default;
    ~VulkanFilterEffect();

    bool Initialize(Vulkan::Device *device, unsigned int multisampleLimit = 8);
    void Shutdown();
    bool BeginScene(Vulkan::Device *device, Vulkan::Context *context, int width, int height, const float clearColor[4]);
    void ClearDepth(Vulkan::Context *context);
    // Resolves the multisampled scene once per frame; returns the single-sample
    // linear scene.
    Vulkan::Image *ResolveScene(Vulkan::Context *context);
    // Composes into target. basis replaces the resolved scene (the temporal
    // antialiasing history) when not null; overlays (from SeparateOverlays) are
    // shown over the composed world as drawn. With FXAA or SMAA the world is
    // composed into an 8-bit display image that the filter then writes to target.
    // target stays bound afterwards: the UI draws onto it.
    void Apply(Vulkan::Context *context, Vulkan::Image *target, int width, int height, Vulkan::Image *basis = nullptr,
        Vulkan::Image *overlays = nullptr);
    // Off releases the anti-aliasing targets.
    void SetPostAntiAliasing(PostAntiAliasing mode);
    PostAntiAliasing PostAntiAliasingMode() const { return postAntiAliasing_; }
    // Receives the bloom, adaptation, composition and anti-aliasing spans of Apply.
    void SetPassTimer(GpuPassTimer *timer) { passTimer_ = timer; }
    // Copies the scene drawn so far (the world and its effects, before HUD
    // or portraits drawn into the scene) into the world layer. A scene smaller
    // than the output (RenderScale) continues in an output-sized overlay target
    // that starts as the enlarged scene, so overlays keep the output's pixels.
    bool CaptureWorldLayer(Vulkan::Context *context, int outputWidth, int outputHeight);
    bool OverlayTargetActive() const { return overlayActive_; }
    Vulkan::Image *WorldLayer() const { return layers_[0].get(); }
    // The resolved scene where later draws changed the world layer, alpha
    // one there and zero elsewhere; null without targets.
    Vulkan::Image *SeparateOverlays(Vulkan::Context *context);
    bool ReadScene(Vulkan::Device *device, Vulkan::Context *context, std::vector<unsigned char> &rgba, int &width,
        int &height);

    void SetSettings(const FilterEffectSettings &settings);
    void SetBrightContrastAlpha(unsigned int alpha);
    void SetHdrSettings(const HdrCompositionSettings &settings) { hdr_ = settings; }
    // Replaces the colour grading table; an empty table disables grading.
    void SetColorGrading(Vulkan::Device *device, const ColorGradingTable &table);
    // True once a scene target holds the frame: draws then write linear light.
    bool SceneLinear() const { return scene_ != nullptr; }
    // Presentation time of the frame being composed; drives eye adaptation.
    void SetFrameSeconds(float seconds) { frameSeconds_ = seconds; }
    const HdrCompositionSettings &HdrSettings() const { return hdr_; }
    const ColorGradingTable &ColorGrading() const { return grading_; }
    // Contrast-adaptive sharpening of the next composition, 0 to 1 (0 disables).
    void SetSharpening(float sharpening) { sharpening_ = sharpening; }
    const FilterEffectSettings &Settings() const { return settings_; }
    bool Ready() const { return ready_; }
    unsigned int SampleCount() const { return sampleCount_; }
    // Configured limit, and the cap of the next scene allocation (at most the limit).
    unsigned int SampleLimit() const { return multisampleLimit_; }
    void SetSampleCap(unsigned int cap) { sampleCap_ = cap < 1 ? 1 : cap; }
    // Scene color (RGBA16F) and depth-stencil (D24S8) bytes per sample.
    static constexpr std::uint64_t kSceneBytesPerSample = 8 + 4;
    static constexpr int kFilterModes = 14;
    std::uint64_t OptionalTargetTexels() const
    {
        return (history_[1] ? std::uint64_t(historyWidth_) * historyHeight_ * 2 : 0) +
            (quarter_ ? std::uint64_t(quarterWidth_) * quarterHeight_ : 0);
    }
    // Single-sample half-float texels of the allocated bloom chain.
    std::uint64_t BloomTargetTexels() const
    {
        std::uint64_t texels = 0;
        for(unsigned int level = 0; level < bloomLevels_; ++level)
        {
            int levelWidth = 0, levelHeight = 0;
            BloomLevelSize(width_, height_, level, &levelWidth, &levelHeight);
            texels += std::uint64_t(levelWidth) * levelHeight;
        }
        return texels;
    }

  private:
    using ImagePointer = std::unique_ptr<Vulkan::Image>;
    void BeginSpan(GpuProfilePass pass) { if(passTimer_) passTimer_->Begin(pass); }
    void EndSpan(GpuProfilePass pass) { if(passTimer_) passTimer_->End(pass); }
    bool ResizeSceneTarget(Vulkan::Device &device, int width, int height);
    void ReleaseSceneTarget();
    // format VK_FORMAT_UNDEFINED: the scene's RGBA16F.
    ImagePointer CreateColorTarget(Vulkan::Device &device, int width, int height, const char *name,
        VkFormat format = VK_FORMAT_UNDEFINED);
    // width and height are the output's, which the motion accumulation keeps.
    void EnsureEffectTargets(Vulkan::Device &device, int width, int height);
    bool EnsureLayerTargets(Vulkan::Device &device);
    bool EnsureOverlayTargets(Vulkan::Device &device, int width, int height);
    void ReleaseOverlayTargets();
    void DrawPass(Vulkan::Context &context, Vulkan::Image *target, int width, int height, Vulkan::Image *primary,
        Vulkan::Image *secondary, int mode, int sourceWidth, int sourceHeight, Vulkan::Image *bloom = nullptr,
        Vulkan::Image *adaptation = nullptr);
    void DrawBloom(Vulkan::Context &context, Vulkan::Image *basis);
    void ReleaseBloom();
    // Reduces the scene to its mean log luminance and advances the adapted
    // averages; returns the image holding them, or null when disabled.
    Vulkan::Image *DrawAdaptation(Vulkan::Context &context, Vulkan::Image *basis);
    void ReleaseAdaptation();
    bool EnsureAntiAliasingTargets(Vulkan::Device &device, int width, int height);
    void ReleaseAntiAliasingTargets();
    void DrawAntiAliasing(Vulkan::Context &context, Vulkan::Image *target, int width, int height,
        Vulkan::Image *overlays);
    // pass: 0 FXAA, 1 SMAA edge detection, 2 SMAA blending weights, 3 SMAA blending.
    void DrawAntiAliasingPass(Vulkan::Context &context, Vulkan::Image *target, int width, int height, int pass,
        Vulkan::Image *overlays);
    Vulkan::Image *SceneView() const { return resolved_ ? resolved_.get() : scene_.get(); }

    GpuPassTimer *passTimer_ = nullptr;
    Vulkan::Device *device_ = nullptr;
    bool ready_ = false;
    int width_ = 0, height_ = 0;
    int quarterWidth_ = 0, quarterHeight_ = 0;
    unsigned int sampleCount_ = 1;
    unsigned int multisampleLimit_ = 8;
    unsigned int sampleCap_ = 8;
    unsigned int allocatedCap_ = 0;
    FilterEffectSettings settings_;
    HdrCompositionSettings hdr_;
    ColorGradingTable grading_;
    float sharpening_ = 0.0f;
    ImagePointer grading3d_;
    Vulkan::Image *overlayView_ = nullptr;

    // The multisampled scene resolves into resolved_; at 1x the scene is sampled directly.
    ImagePointer scene_, resolved_, depth_;
    ImagePointer history_[2];
    int historyWidth_ = 0, historyHeight_ = 0;
    // World layer and the overlays drawn after it.
    ImagePointer layers_[2];
    bool layerAllocationAttempted_ = false;
    // Output-sized overlay target: drawn, its starting image, the separated overlays.
    ImagePointer overlays_[3], overlayDepth_;
    int overlayWidth_ = 0, overlayHeight_ = 0;
    bool overlayActive_ = false;
    ImagePointer quarter_;
    int historyRead_ = 0;
    bool historyValid_ = false;
    bool sceneResolved_ = false;
    bool historyAllocationAttempted_ = false;
    bool quarterAllocationAttempted_ = false;
    ImagePointer bloom_[kMaxBloomLevels];
    unsigned int bloomLevels_ = 0;
    bool bloomAllocationAttempted_ = false;
    static constexpr unsigned int kAdaptationLevels = sizeof(kAdaptationLevelChain) / sizeof(kAdaptationLevelChain[0]);
    ImagePointer adaptationLevels_[kAdaptationLevels];
    ImagePointer adaptation_[2];
    int adaptationRead_ = 0;
    bool adaptationValid_ = false;
    bool adaptationAllocationAttempted_ = false;
    float frameSeconds_ = 0.0f;
    float adaptParameters_[4] = {};

    PostAntiAliasing postAntiAliasing_ = PostAntiAliasing::Off;
    bool lumaAlpha_ = false;
    // The composed display image, SMAA's edges and blending weights, at the output size.
    ImagePointer display_, edges_, weights_;
    int displayWidth_ = 0, displayHeight_ = 0;
    PostAntiAliasing allocatedAntiAliasing_ = PostAntiAliasing::Off;
    bool antiAliasingAllocationAttempted_ = false;
    ImagePointer smaaArea_, smaaSearch_;

    // One program per pass mode (filter.frag's PRISTON_FILTER_MODE).
    Vulkan::Program programs_[kFilterModes];
    Vulkan::Program antiAliasingPrograms_[4];
    VkSampler sampler_ = VK_NULL_HANDLE;
    Vulkan::BlendState blend_{};
};
} // namespace Priston::Render
