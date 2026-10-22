#pragma once

#include <vector>
#include <cstdint>

#include "render/passes/FilterEffectSettings.h"
#include "render/profiling/GpuFrameProfiler.h"
#include "render/shared/HdrComposition.h"
#include "render/shared/PassConstants.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLHeaders.h"

namespace Priston
{
namespace Render
{
	class OpenGLFilterEffect
	{
	public:
		// The scene framebuffer owns MSAA: the largest of 8/4/2/1 samples within the
		// limit and GL_MAX_SAMPLES that allocates. The window stays single-sample.
		bool Initialize(OpenGLRenderBackend *backend, unsigned int multisampleLimit = 8);
		void Shutdown();
		bool BeginScene(OpenGLRenderBackend *, OpenGLRenderBackend *, int, int, const float clearColor[4]);
		void ClearDepth(OpenGLRenderBackend *backend);
		// Resolves the multisampled scene once per frame; returns the single-sample
		// linear scene texture, or zero without composition targets.
		GLuint ResolveScene(OpenGLRenderBackend * = nullptr);
		// Composes into the presentation target. basis replaces the resolved
		// scene (the temporal antialiasing history) when nonzero; overlays (from
		// SeparateOverlays) are shown over the composed world as drawn.
		void Apply(OpenGLRenderBackend *, void *, int width, int height, GLuint basis = 0, GLuint overlays = 0);
		// Receives the bloom, adaptation and final composition spans of Apply.
		void SetPassTimer(GpuPassTimer *timer) { passTimer_ = timer; }
		// Copies the scene drawn so far (the world and its effects, before HUD
		// or portraits drawn into the scene) into the world layer. A scene smaller
		// than the output (RenderScale) continues in an output-sized overlay target
		// that starts as the enlarged scene, so overlays keep the output's pixels.
		bool CaptureWorldLayer(OpenGLRenderBackend *, int outputWidth, int outputHeight);
		bool OverlayTargetActive() const { return overlayActive_; }
		GLuint WorldLayer() const { return layerTextures_[0]; }
		// The resolved scene where later draws changed the world layer, alpha
		// one there and zero elsewhere; zero without targets.
		GLuint SeparateOverlays(OpenGLRenderBackend *context);
		bool ReadScene(OpenGLRenderBackend *, OpenGLRenderBackend *,
			std::vector<unsigned char> &rgba, int &width, int &height);
		void SetBrightContrastAlpha(unsigned int alpha);
		void SetSettings(const FilterEffectSettings &settings);
		void SetHdrSettings(const HdrCompositionSettings &settings) { hdr_ = settings; }
		// Replaces the colour grading table; an empty table disables grading.
		void SetColorGrading(OpenGLRenderBackend *backend, const ColorGradingTable &table);
		// True while the scene is drawn into the linear HDR target (set by
		// BeginScene); false when it is drawn display-encoded without composition.
		bool SceneLinear() const { return hdrScene_; }
		// Presentation time of the frame being composed; drives eye adaptation.
		void SetFrameSeconds(float seconds) { frameSeconds_ = seconds; }
		const HdrCompositionSettings &HdrSettings() const { return hdr_; }
		const ColorGradingTable &ColorGrading() const { return grading_; }
		// Contrast-adaptive sharpening of the next composition, 0 to 1 (0 disables).
		void SetSharpening(float sharpening) { sharpening_ = sharpening; }
		const FilterEffectSettings &Settings() const { return settings_; }
		unsigned int SampleCount() const { return sampleCount_; }
		// Configured limit, and the cap of the next scene allocation (at most the limit).
		unsigned int SampleLimit() const { return multisampleLimit_; }
		void SetSampleCap(unsigned int cap) { sampleCap_ = cap < 1 ? 1 : cap; }
		// Scene color (RGBA16F) and depth-stencil (DEPTH24_STENCIL8) bytes per sample.
		static constexpr std::uint64_t kSceneBytesPerSample = 8 + 4;
		std::uint64_t OptionalTargetTexels() const
		{
			return (historyFramebuffers_[1] ? std::uint64_t(historyWidth_) * historyHeight_ * 2 : 0) +
				(quarterFramebuffer_ ? std::uint64_t(quarterWidth_) * quarterHeight_ : 0);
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
		void BeginSpan(GpuProfilePass pass) { if(passTimer_) passTimer_->Begin(pass); }
		void EndSpan(GpuProfilePass pass) { if(passTimer_) passTimer_->End(pass); }
		GpuPassTimer *passTimer_ = nullptr;
		bool ResizeTargets(int width, int height);
		bool AllocateScene(int width, int height, unsigned int samples);
		void ReleaseTargets();
		void ReleaseBloom();
		// width and height are the output's, which the motion accumulation keeps.
		void EnsureEffectTargets(int width, int height);
		void DrawPass(GLuint target, int width, int height, GLuint primary,
			GLuint secondary, int mode, int sourceWidth, int sourceHeight, GLuint bloom = 0, GLuint adaptation = 0);
		void DrawBloom(GLuint basis);
		// Reduces the scene to its mean log luminance and advances the adapted
		// averages; returns the texture holding them, or zero when disabled.
		GLuint DrawAdaptation(GLuint basis);
		void ReleaseAdaptation();

		FilterEffectSettings settings_;
		HdrCompositionSettings hdr_;
		GLuint program_ = 0;
		// Multisampled half-float scene with depth/stencil, resolved into sceneTexture_.
		GLuint sceneColorBuffer_ = 0;
		GLuint sceneDepthBuffer_ = 0;
		GLuint sceneMultisampleFramebuffer_ = 0;
		GLuint sceneTexture_ = 0;
		GLuint sceneFramebuffer_ = 0;
		GLuint historyTextures_[2] = {};
		GLuint historyFramebuffers_[2] = {};
		int historyWidth_ = 0, historyHeight_ = 0;
		// World layer and the overlays drawn after it.
		GLuint layerTextures_[2] = {};
		GLuint layerFramebuffers_[2] = {};
		bool layerAllocationAttempted_ = false;
		bool EnsureLayerTargets();
		// Output-sized overlay target: drawn, its starting image, the separated overlays.
		GLuint overlayTextures_[3] = {};
		GLuint overlayFramebuffers_[3] = {};
		GLuint overlayDepthBuffer_ = 0;
		int overlayWidth_ = 0, overlayHeight_ = 0;
		bool overlayActive_ = false;
		bool EnsureOverlayTargets(int width, int height);
		void ReleaseOverlayTargets();
		GLuint quarterTexture_ = 0;
		GLuint quarterFramebuffer_ = 0;
		GLuint bloomTextures_[kMaxBloomLevels] = {};
		GLuint bloomFramebuffers_[kMaxBloomLevels] = {};
		unsigned int bloomLevels_ = 0;
		static constexpr unsigned int kAdaptationLevels = sizeof(kAdaptationLevelChain) / sizeof(kAdaptationLevelChain[0]);
		GLuint adaptationLevelTextures_[kAdaptationLevels] = {};
		GLuint adaptationLevelFramebuffers_[kAdaptationLevels] = {};
		GLuint adaptationTextures_[2] = {};
		GLuint adaptationFramebuffers_[2] = {};
		int adaptationRead_ = 0;
		bool adaptationValid_ = false;
		bool adaptationAllocationAttempted_ = false;
		float frameSeconds_ = 0.0f;
		float adaptParameters_[4] = {};
		GLuint constantBuffer_ = 0;
		ColorGradingTable grading_;
		float sharpening_ = 0.0f;
		GLuint gradingTexture_ = 0;
		GLuint overlayTexture_ = 0;
		int width_ = 0;
		int height_ = 0;
		int quarterWidth_ = 0;
		int quarterHeight_ = 0;
		int historyRead_ = 0;
		bool historyValid_ = false;
		bool historyAllocationAttempted_ = false;
		bool quarterAllocationAttempted_ = false;
		bool bloomAllocationAttempted_ = false;
		// False when the scene framebuffer could not be allocated: the scene is then
		// drawn and presented in the default framebuffer without HDR composition.
		bool hdrScene_ = false;
		bool sceneResolved_ = false;
		unsigned int sampleCount_ = 1;
		unsigned int targetSamples_ = 0;
		unsigned int multisampleLimit_ = 8;
		unsigned int sampleCap_ = 8;
		unsigned int allocatedCap_ = 0;
		// Size and cap whose scene allocation failed at every sample count; retried after a change.
		int failedWidth_ = 0, failedHeight_ = 0;
		unsigned int failedCap_ = 0;
		int sceneWidth_ = 0, sceneHeight_ = 0;
	};
}
}
