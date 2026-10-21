#pragma once

#include <cstdint>
#include <d3d11.h>

#include "render/shared/PassConstants.h"

namespace Priston
{
namespace Render
{
	// Depth of field (depth_of_field.frag): the half-resolution copy, tile and
	// neighbourhood maxima (RG16F), background and foreground layers (half
	// resolution) and the full-resolution result, all RGBA16F unless noted.
	class D3D11DepthOfField
	{
	public:
		~D3D11DepthOfField();

		bool Initialize(ID3D11Device *device);
		void Shutdown();
		// Returns color focused by the camera depth, or null when targets cannot
		// be allocated. Bound state is the caller's.
		ID3D11ShaderResourceView *Apply(ID3D11Device *device, ID3D11DeviceContext *context,
			ID3D11ShaderResourceView *color, ID3D11ShaderResourceView *depth, int width, int height, int tileSize,
			DepthOfFieldShaderConstants constants);

		bool Ready() const { return pixelShader_ != nullptr; }
		std::uint64_t TargetTexels() const;

	private:
		static constexpr unsigned int kTargets = 6;
		bool ResizeTargets(ID3D11Device *device, int width, int height, int tileSize);
		void ReleaseTargets();

		int width_ = 0, height_ = 0, tileSize_ = 0;
		int sizes_[kTargets][2] = {};
		ID3D11Texture2D *textures_[kTargets] = {};
		ID3D11RenderTargetView *targets_[kTargets] = {};
		ID3D11ShaderResourceView *views_[kTargets] = {};
		ID3D11VertexShader *vertexShader_ = nullptr;
		ID3D11PixelShader *pixelShader_ = nullptr;
		ID3D11Buffer *constantBuffer_ = nullptr;
		ID3D11SamplerState *sampler_ = nullptr;
		ID3D11DepthStencilState *depthDisabledState_ = nullptr;
		ID3D11BlendState *opaqueBlendState_ = nullptr;
		ID3D11RasterizerState *rasterizerState_ = nullptr;
	};
}
}
