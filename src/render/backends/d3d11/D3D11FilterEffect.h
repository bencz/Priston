#pragma once

#include <d3d11.h>
#include <cstdint>
#include <windows.h>

#include "render/passes/FilterEffectSettings.h"

namespace Priston
{
namespace Render
{
	class D3D11FilterEffect
	{
	public:
		D3D11FilterEffect();
		~D3D11FilterEffect();

		bool Initialize(ID3D11Device *device);
		void Shutdown();
		bool BeginScene(ID3D11Device *device, ID3D11DeviceContext *context, int width, int height, const float clearColor[4]);
		void ClearDepth(ID3D11DeviceContext *context);
		void Apply(ID3D11DeviceContext *context, ID3D11RenderTargetView *targetView, int width, int height);

		void SetSettings(const FilterEffectSettings &settings);
		void SetBrightContrastAlpha(unsigned int alpha);
		const FilterEffectSettings &Settings() const { return settings_; }
		bool Ready() const { return ready_; }
		UINT SampleCount() const { return sampleCount_; }
		std::uint64_t OptionalTargetTexels() const
		{
			return (historyShaderViews_[1] ? std::uint64_t(width_) * height_ * 2 : 0) +
				(quarterShaderView_ ? std::uint64_t(quarterWidth_) * quarterHeight_ : 0);
		}

	private:
		bool ResizeSceneTarget(ID3D11Device *device, int width, int height);
		void ReleaseSceneTarget();
		void EnsureEffectTargets(ID3D11DeviceContext* context);
		void DrawPass(ID3D11DeviceContext *context, ID3D11RenderTargetView *target,
			int width, int height, ID3D11ShaderResourceView *primary,
			ID3D11ShaderResourceView *secondary, int mode);

		bool ready_;
		int width_;
		int height_;
		int quarterWidth_;
		int quarterHeight_;
		UINT sampleCount_;
		FilterEffectSettings settings_;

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
		ID3D11Texture2D *quarterTexture_;
		ID3D11RenderTargetView *quarterTargetView_;
		ID3D11ShaderResourceView *quarterShaderView_;
		ID3D11Texture2D *depthTexture_;
		ID3D11DepthStencilView *depthView_;
		int historyRead_;
		bool historyValid_;
		bool historyAllocationAttempted_ = false;
		bool quarterAllocationAttempted_ = false;

		ID3D11VertexShader *vertexShader_;
		ID3D11PixelShader *pixelShader_;
		ID3D11Buffer *constantBuffer_;
		ID3D11SamplerState *sampler_;
		ID3D11DepthStencilState *depthDisabledState_;
		ID3D11BlendState *blendState_;
		ID3D11RasterizerState *rasterizerState_;
	};
}
}
