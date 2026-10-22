#pragma once

#include <cstdint>
#include <d3d11.h>

#include "render/shared/PassConstants.h"

namespace Priston
{
namespace Render
{
	// Volumetric sunlight (volumetric.frag): half-resolution in-scattering
	// (RGBA16F, alpha the depth it was evaluated at), its accumulated history
	// and the full-resolution scene with the light added.
	class D3D11VolumetricLight
	{
	public:
		~D3D11VolumetricLight();

		bool Initialize(ID3D11Device *device);
		void Shutdown();
		// Returns the scene with the scattered light, or null when targets cannot be
		// allocated. Bound state is the caller's.
		ID3D11ShaderResourceView *Apply(ID3D11Device *device, ID3D11DeviceContext *context,
			ID3D11ShaderResourceView *scene, ID3D11ShaderResourceView *depth, ID3D11ShaderResourceView *const *cascades,
			int width, int height, VolumetricShaderConstants constants);

		bool Ready() const { return pixelShader_ != nullptr; }
		std::uint64_t TargetTexels() const
		{
			return std::uint64_t(width_) * height_ + 3 * std::uint64_t((width_ + 1) / 2) * ((height_ + 1) / 2);
		}

	private:
		bool ResizeTargets(ID3D11Device *device, int width, int height);
		void ReleaseTargets();

		int width_ = 0, height_ = 0;
		// 0 this frame's march, 1 the composed scene, 2 and 3 the history.
		ID3D11Texture2D *textures_[4] = {};
		ID3D11RenderTargetView *targets_[4] = {};
		ID3D11ShaderResourceView *views_[4] = {};
		unsigned int historyRead_ = 2;
		bool historyValid_ = false;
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
