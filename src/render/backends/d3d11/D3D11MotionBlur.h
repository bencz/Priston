#pragma once

#include <cstdint>
#include <d3d11.h>

#include "render/shared/PassConstants.h"

namespace Priston
{
namespace Render
{
	// Velocity motion blur (motion_blur.frag): per-pixel blur vector and view
	// depth (RGBA16F), row maxima (RG16F, one texel per tile column and pixel
	// row), tile and neighbourhood maxima (RG16F, one texel per tile) and the
	// full-resolution RGBA16F result.
	class D3D11MotionBlur
	{
	public:
		~D3D11MotionBlur();

		bool Initialize(ID3D11Device *device);
		void Shutdown();
		// Blurs color by the camera depth's motion; returns the result, or null
		// when targets cannot be allocated. Bound state is the caller's.
		ID3D11ShaderResourceView *Apply(ID3D11Device *device, ID3D11DeviceContext *context,
			ID3D11ShaderResourceView *color, ID3D11ShaderResourceView *motion, ID3D11ShaderResourceView *depth,
			int width, int height, int tileSize, MotionBlurShaderConstants constants);

		bool Ready() const { return pixelShader_ != nullptr; }
		std::uint64_t TargetTexels() const
		{
			return std::uint64_t(width_) * height_ * 2 + std::uint64_t(tileWidth_) * height_ +
				std::uint64_t(tileWidth_) * tileHeight_ * 2;
		}

	private:
		bool ResizeTargets(ID3D11Device *device, int width, int height, int tileSize);
		void ReleaseTargets();
		void DrawPass(ID3D11DeviceContext *context, ID3D11RenderTargetView *target, int width, int height,
			const MotionBlurShaderConstants &constants, ID3D11ShaderResourceView *tiles,
			ID3D11ShaderResourceView *prepared);

		int width_ = 0, height_ = 0, tileSize_ = 0, tileWidth_ = 0, tileHeight_ = 0;
		static constexpr unsigned int kPasses = 5;
		ID3D11Texture2D *textures_[kPasses] = {};
		ID3D11RenderTargetView *targets_[kPasses] = {};
		ID3D11ShaderResourceView *views_[kPasses] = {};
		ID3D11VertexShader *vertexShader_ = nullptr;
		ID3D11PixelShader *pixelShader_ = nullptr;
		ID3D11Buffer *constantBuffer_ = nullptr;
		ID3D11SamplerState *sampler_ = nullptr;
		ID3D11DepthStencilState *depthDisabledState_ = nullptr;
		ID3D11BlendState *opaqueBlendState_ = nullptr;
		ID3D11RasterizerState *rasterizerState_ = nullptr;
		ID3D11ShaderResourceView *color_ = nullptr, *motion_ = nullptr, *depth_ = nullptr;
	};
}
}
