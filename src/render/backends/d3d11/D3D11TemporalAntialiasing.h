#pragma once

#include <cstdint>
#include <d3d11.h>

#include "render/shared/PassConstants.h"

namespace Priston
{
namespace Render
{
	// Temporal antialiasing resolve (temporal.frag): two full-resolution RGBA16F
	// histories, the one written this frame becomes the composition's scene.
	class D3D11TemporalAntialiasing
	{
	public:
		~D3D11TemporalAntialiasing();

		bool Initialize(ID3D11Device *device);
		void Shutdown();
		// Blends the resolved scene into the history; returns the new history, or
		// null when targets cannot be allocated. Bound state is the caller's.
		ID3D11ShaderResourceView *Resolve(ID3D11Device *device, ID3D11DeviceContext *context,
			ID3D11ShaderResourceView *scene, ID3D11ShaderResourceView *motion, ID3D11ShaderResourceView *depth,
			int width, int height, const TemporalShaderConstants &constants);

		bool Ready() const { return pixelShader_ != nullptr; }
		// The latest resolved history: the previous frame until this frame resolves.
		ID3D11ShaderResourceView *HistoryView() const { return historyViews_[read_]; }
		int Width() const { return width_; }
		int Height() const { return height_; }
		std::uint64_t TargetTexels() const { return std::uint64_t(width_) * height_ * 2; }

	private:
		bool ResizeTargets(ID3D11Device *device, int width, int height);
		void ReleaseTargets();

		int width_ = 0, height_ = 0;
		int read_ = 0;
		ID3D11Texture2D *historyTextures_[2] = {};
		ID3D11RenderTargetView *historyTargets_[2] = {};
		ID3D11ShaderResourceView *historyViews_[2] = {};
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
