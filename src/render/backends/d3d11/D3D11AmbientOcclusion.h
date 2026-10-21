#pragma once

#include <cstdint>
#include <d3d11.h>

#include "render/shared/PassConstants.h"

namespace Priston
{
namespace Render
{
	// Screen-space ambient occlusion and contact shadows of the camera depth:
	// two half-resolution RGBA16F targets (raw, filtered), allocated at first use.
	class D3D11AmbientOcclusion
	{
	public:
		~D3D11AmbientOcclusion();

		bool Initialize(ID3D11Device *device);
		void Shutdown();
		// Evaluates and filters the occlusion of a width x height camera depth.
		// Bound targets and viewport are restored.
		bool Resolve(ID3D11Device *device, ID3D11DeviceContext *context, ID3D11ShaderResourceView *depth,
			int width, int height, const AmbientOcclusionShaderConstants &constants);

		bool Ready() const { return vertexShader_ != nullptr; }
		// Filtered result (x ambient visibility, y sun visibility, z camera distance).
		ID3D11ShaderResourceView *View() const { return occlusionViews_[1]; }
		std::uint64_t TargetTexels() const { return std::uint64_t(halfWidth_) * halfHeight_ * 2; }

	private:
		bool ResizeTargets(ID3D11Device *device, int width, int height);
		void ReleaseTargets();
		void DrawPass(ID3D11DeviceContext *context, ID3D11PixelShader *shader, ID3D11RenderTargetView *target,
			ID3D11ShaderResourceView *source);

		int halfWidth_ = 0, halfHeight_ = 0;
		ID3D11Texture2D *occlusionTextures_[2] = {};
		ID3D11RenderTargetView *occlusionTargets_[2] = {};
		ID3D11ShaderResourceView *occlusionViews_[2] = {};
		ID3D11VertexShader *vertexShader_ = nullptr;
		ID3D11PixelShader *occlusionShader_ = nullptr;
		ID3D11PixelShader *filterShader_ = nullptr;
		ID3D11Buffer *constantBuffer_ = nullptr;
		ID3D11DepthStencilState *depthDisabledState_ = nullptr;
		ID3D11BlendState *opaqueBlendState_ = nullptr;
		ID3D11RasterizerState *rasterizerState_ = nullptr;
	};
}
}
