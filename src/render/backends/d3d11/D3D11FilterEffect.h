#pragma once

#include <d3d11.h>
#include <vector>
#include <cstdint>
#include <windows.h>

#include "render/passes/FilterEffectSettings.h"
#include "render/profiling/GpuFrameProfiler.h"
#include "render/shared/HdrComposition.h"

namespace Priston
{
namespace Render
{
	class D3D11FilterEffect
	{
	public:
		D3D11FilterEffect();
		~D3D11FilterEffect();

		bool Initialize(ID3D11Device *device, unsigned int multisampleLimit = 8);
		void Shutdown();
		bool BeginScene(ID3D11Device *device, ID3D11DeviceContext *context, int width, int height, const float clearColor[4]);
		void ClearDepth(ID3D11DeviceContext *context);
		// Resolves the multisampled scene once per frame; returns the single-sample
		// linear scene view.
		ID3D11ShaderResourceView *ResolveScene(ID3D11DeviceContext *context);
		// Composes into targetView. basis replaces the resolved scene (the
		// temporal antialiasing history) when not null; overlays (from
		// SeparateOverlays) are shown over the composed world as drawn.
		void Apply(ID3D11DeviceContext *context, ID3D11RenderTargetView *targetView, int width, int height,
			ID3D11ShaderResourceView *basis = nullptr, ID3D11ShaderResourceView *overlays = nullptr);
		// Receives the bloom, adaptation and final composition spans of Apply.
		void SetPassTimer(GpuPassTimer *timer) { passTimer_ = timer; }
		// Copies the scene drawn so far (the world and its effects, before HUD
		// or portraits drawn into the scene) into the world layer. A scene smaller
		// than the output (RenderScale) continues in an output-sized overlay target
		// that starts as the enlarged scene, so overlays keep the output's pixels.
		bool CaptureWorldLayer(ID3D11DeviceContext *context, int outputWidth, int outputHeight);
		bool OverlayTargetActive() const { return overlayActive_; }
		ID3D11ShaderResourceView *WorldLayer() const { return layerShaderViews_[0]; }
		// The resolved scene where later draws changed the world layer, alpha
		// one there and zero elsewhere; null without targets.
		ID3D11ShaderResourceView *SeparateOverlays(ID3D11DeviceContext *context);
		bool ReadScene(ID3D11Device *device, ID3D11DeviceContext *context,
			std::vector<unsigned char> &rgba, int &width, int &height);

		void SetSettings(const FilterEffectSettings &settings);
		void SetBrightContrastAlpha(unsigned int alpha);
		void SetHdrSettings(const HdrCompositionSettings &settings) { hdr_ = settings; }
		// Replaces the colour grading table; an empty table disables grading.
		void SetColorGrading(ID3D11Device *device, const ColorGradingTable &table);
		// True once a scene target holds the frame: draws then write linear light.
		bool SceneLinear() const { return sceneTexture_ != nullptr; }
		// Presentation time of the frame being composed; drives eye adaptation.
		void SetFrameSeconds(float seconds) { frameSeconds_ = seconds; }
		const HdrCompositionSettings &HdrSettings() const { return hdr_; }
		const ColorGradingTable &ColorGrading() const { return grading_; }
		// Contrast-adaptive sharpening of the next composition, 0 to 1 (0 disables).
		void SetSharpening(float sharpening) { sharpening_ = sharpening; }
		const FilterEffectSettings &Settings() const { return settings_; }
		bool Ready() const { return ready_; }
		UINT SampleCount() const { return sampleCount_; }
		// Configured limit, and the cap of the next scene allocation (at most the limit).
		UINT SampleLimit() const { return multisampleLimit_; }
		void SetSampleCap(unsigned int cap) { sampleCap_ = cap < 1 ? 1 : cap; }
		// Scene color (RGBA16F) and depth-stencil (D24S8) bytes per sample.
		static constexpr std::uint64_t kSceneBytesPerSample = 8 + 4;
		std::uint64_t OptionalTargetTexels() const
		{
			return (historyShaderViews_[1] ? std::uint64_t(historyWidth_) * historyHeight_ * 2 : 0) +
				(quarterShaderView_ ? std::uint64_t(quarterWidth_) * quarterHeight_ : 0);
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
		bool ResizeSceneTarget(ID3D11Device *device, int width, int height);
		void ReleaseSceneTarget();
		// width and height are the output's, which the motion accumulation keeps.
		void EnsureEffectTargets(ID3D11DeviceContext* context, int width, int height);
		void DrawPass(ID3D11DeviceContext *context, ID3D11RenderTargetView *target,
			int width, int height, ID3D11ShaderResourceView *primary,
			ID3D11ShaderResourceView *secondary, int mode, int sourceWidth, int sourceHeight,
			ID3D11ShaderResourceView *bloom = nullptr, ID3D11ShaderResourceView *adaptation = nullptr);
		void DrawBloom(ID3D11DeviceContext *context, ID3D11ShaderResourceView *basis);
		void ReleaseBloom();
		// Reduces the scene to its mean log luminance and advances the adapted
		// averages; returns the view holding them, or null when disabled.
		ID3D11ShaderResourceView *DrawAdaptation(ID3D11DeviceContext *context, ID3D11ShaderResourceView *basis);
		void ReleaseAdaptation();

		bool ready_;
		int width_;
		int height_;
		int quarterWidth_;
		int quarterHeight_;
		UINT sampleCount_;
		UINT multisampleLimit_ = 8;
		UINT sampleCap_ = 8;
		UINT allocatedCap_ = 0;
		FilterEffectSettings settings_;
		HdrCompositionSettings hdr_;
		ColorGradingTable grading_;
		float sharpening_ = 0.0f;
		ID3D11ShaderResourceView *gradingView_ = nullptr;
		ID3D11ShaderResourceView *overlayView_ = nullptr;

		ID3D11Texture2D *sceneTexture_;
		ID3D11RenderTargetView *sceneTargetView_;
		ID3D11ShaderResourceView *sceneShaderView_;
		// When MSAA is active (sampleCount_ > 1) the scene renders to the multisampled
		// sceneTexture_, which cannot be Sample()d. It is resolved into this single-
		// sample texture each frame and sceneShaderView_ points here. When sampleCount_
		// == 1 this stays null and sceneShaderView_ points straight at sceneTexture_.
		ID3D11Texture2D *resolvedTexture_;
		ID3D11Texture2D *historyTextures_[2];
		ID3D11RenderTargetView *historyTargetViews_[2];
		ID3D11ShaderResourceView *historyShaderViews_[2];
		int historyWidth_ = 0, historyHeight_ = 0;
		// World layer and the overlays drawn after it.
		ID3D11Texture2D *layerTextures_[2] = {};
		ID3D11RenderTargetView *layerTargetViews_[2] = {};
		ID3D11ShaderResourceView *layerShaderViews_[2] = {};
		bool layerAllocationAttempted_ = false;
		bool EnsureLayerTargets(ID3D11DeviceContext *context);
		bool EnsureOverlayTargets(ID3D11DeviceContext *context, int width, int height);
		void ReleaseOverlayTargets();
		// Output-sized overlay target: drawn, its starting image, the separated overlays.
		ID3D11Texture2D *overlayTextures_[3] = {};
		ID3D11RenderTargetView *overlayTargetViews_[3] = {};
		ID3D11ShaderResourceView *overlayShaderViews_[3] = {};
		ID3D11Texture2D *overlayDepthTexture_ = nullptr;
		ID3D11DepthStencilView *overlayDepthView_ = nullptr;
		int overlayWidth_ = 0, overlayHeight_ = 0;
		bool overlayActive_ = false;
		void BindPassPipeline(ID3D11DeviceContext *context);
		ID3D11Texture2D *quarterTexture_;
		ID3D11RenderTargetView *quarterTargetView_;
		ID3D11ShaderResourceView *quarterShaderView_;
		ID3D11Texture2D *depthTexture_;
		ID3D11DepthStencilView *depthView_;
		int historyRead_;
		bool historyValid_;
		bool sceneResolved_ = false;
		bool historyAllocationAttempted_ = false;
		bool quarterAllocationAttempted_ = false;
		ID3D11Texture2D *bloomTextures_[kMaxBloomLevels] = {};
		ID3D11RenderTargetView *bloomTargetViews_[kMaxBloomLevels] = {};
		ID3D11ShaderResourceView *bloomShaderViews_[kMaxBloomLevels] = {};
		unsigned int bloomLevels_ = 0;
		bool bloomAllocationAttempted_ = false;
		static constexpr unsigned int kAdaptationLevels = sizeof(kAdaptationLevelChain) / sizeof(kAdaptationLevelChain[0]);
		ID3D11Texture2D *adaptationLevelTextures_[kAdaptationLevels] = {};
		ID3D11RenderTargetView *adaptationLevelTargets_[kAdaptationLevels] = {};
		ID3D11ShaderResourceView *adaptationLevelViews_[kAdaptationLevels] = {};
		ID3D11Texture2D *adaptationTextures_[2] = {};
		ID3D11RenderTargetView *adaptationTargets_[2] = {};
		ID3D11ShaderResourceView *adaptationViews_[2] = {};
		int adaptationRead_ = 0;
		bool adaptationValid_ = false;
		bool adaptationAllocationAttempted_ = false;
		float frameSeconds_ = 0.0f;
		float adaptParameters_[4] = {};

		ID3D11VertexShader *vertexShader_;
		ID3D11PixelShader *pixelShader_;
		ID3D11Buffer *constantBuffer_;
		ID3D11SamplerState *sampler_;
		ID3D11DepthStencilState *depthDisabledState_;
		ID3D11BlendState *blendState_;
		ID3D11BlendState *additiveBlendState_ = nullptr;
		ID3D11RasterizerState *rasterizerState_;
	};
}
}
