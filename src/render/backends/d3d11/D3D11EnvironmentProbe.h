#pragma once

#include <d3d11.h>

#include "render/shared/EnvironmentProbe.h"

namespace Priston
{
namespace Render
{
	// Image-based lighting resources of one render system: the captured backdrop
	// (linear half-float cube with a full mip chain), its GGX-prefiltered specular cube, the
	// diffuse irradiance cube (alpha = mean backdrop luminance) and the split-sum
	// environment BRDF table.
	class D3D11EnvironmentProbe
	{
	public:
		// Direct3D stores cube faces top-down, as the rasterizer writes them.
		static constexpr bool kFacesBottomUp = false;

		D3D11EnvironmentProbe() = default;
		D3D11EnvironmentProbe(const D3D11EnvironmentProbe &) = delete;
		D3D11EnvironmentProbe &operator=(const D3D11EnvironmentProbe &) = delete;
		~D3D11EnvironmentProbe() { Shutdown(); }

		// depth adds a depth buffer to the capture, for world geometry (local
		// reflection probes); backdrops draw without one, in submission order.
		bool Initialize(ID3D11Device *device, bool depth = false);
		void Shutdown();
		bool Ready() const { return filterPixelShader_ != nullptr; }
		// Saves the viewport and scissor that Filter restores.
		void BeginCapture(ID3D11DeviceContext *context);
		// Binds one face of the capture cube, cleared to the color, as the only target.
		void BeginFace(ID3D11DeviceContext *context, unsigned face, const float clearColor[4]);
		// Builds the capture mips and filters them into the specular and irradiance cubes.
		void Filter(ID3D11DeviceContext *context);
		// Ends a capture that does not filter yet (one face of an amortized capture).
		void EndCapture(ID3D11DeviceContext *context);

		ID3D11ShaderResourceView *Specular() const { return specularView_; }
		ID3D11ShaderResourceView *Irradiance() const { return irradianceView_; }
		ID3D11ShaderResourceView *Brdf() const { return brdfView_; }
		ID3D11SamplerState *Sampler() const { return sampler_; }

	private:
		bool CreateCube(ID3D11Device *device, int size, unsigned mips, DXGI_FORMAT storage, DXGI_FORMAT target,
			DXGI_FORMAT view, bool generateMips, ID3D11Texture2D **texture, ID3D11RenderTargetView **targets,
			ID3D11ShaderResourceView **shaderView);
		void Pass(ID3D11DeviceContext *context, ID3D11RenderTargetView *target, int size, unsigned face,
			float roughness, float pass);

		ID3D11Texture2D *capture_ = nullptr;
		ID3D11RenderTargetView *captureTargets_[6] = {};
		ID3D11ShaderResourceView *captureView_ = nullptr;
		ID3D11Texture2D *specular_ = nullptr;
		ID3D11RenderTargetView *specularTargets_[6 * kEnvironmentSpecularMips] = {};
		ID3D11ShaderResourceView *specularView_ = nullptr;
		ID3D11Texture2D *irradiance_ = nullptr;
		ID3D11RenderTargetView *irradianceTargets_[6] = {};
		ID3D11ShaderResourceView *irradianceView_ = nullptr;
		ID3D11Texture2D *brdf_ = nullptr;
		ID3D11ShaderResourceView *brdfView_ = nullptr;
		ID3D11SamplerState *sampler_ = nullptr;
		ID3D11Texture2D *depth_ = nullptr;
		ID3D11DepthStencilView *depthTarget_ = nullptr;
		ID3D11VertexShader *filterVertexShader_ = nullptr;
		ID3D11PixelShader *filterPixelShader_ = nullptr;
		ID3D11Buffer *constants_ = nullptr;
		ID3D11RasterizerState *rasterizer_ = nullptr;
		ID3D11DepthStencilState *depthDisabled_ = nullptr;
		ID3D11BlendState *opaque_ = nullptr;
		unsigned captureMips_ = 0;
		D3D11_VIEWPORT savedViewport_{};
		D3D11_RECT savedScissor_{};
		UINT savedViewports_ = 0, savedScissors_ = 0;
	};
}
}
