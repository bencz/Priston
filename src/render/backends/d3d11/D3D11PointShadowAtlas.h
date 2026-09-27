#pragma once

#include <d3d11.h>

#include "render/scene/PointShadow.h"

namespace Priston
{
namespace Render
{
	// Two depth arrays with one slice per light face: static stage depth and the
	// composed maps sampled by receivers. Faces are written only inside a pass.
	class D3D11PointShadowAtlas
	{
	public:
		static constexpr unsigned int kSliceCount = kPointShadowLightCount * kPointShadowFaceCount;

		~D3D11PointShadowAtlas();

		bool Initialize(ID3D11Device *device, int resolution);
		void Shutdown();
		void BeginPass(ID3D11DeviceContext *context);
		// Binds and clears the static face for stage casters.
		void BeginStaticFace(ID3D11DeviceContext *context, unsigned int slot, unsigned int face);
		void CopyStaticFace(ID3D11DeviceContext *context, unsigned int slot, unsigned int face);
		// Rewrites static depth into the composed face inside an NDC rectangle.
		// Binds its own pipeline state; stage-renderer passes must not span it.
		void RestoreStaticRect(ID3D11DeviceContext *context, unsigned int slot, unsigned int face,
			const PointShadowRect &rect);
		void BindComposedFace(ID3D11DeviceContext *context, unsigned int slot, unsigned int face);
		void EndPass(ID3D11DeviceContext *context);

		bool Ready() const { return ready_; }
		int Resolution() const { return resolution_; }
		float TexelSize() const
		{
			return resolution_ > 0 ? 1.0f / static_cast<float>(resolution_) : 0.0f;
		}
		ID3D11ShaderResourceView *View() const { return views_[Composed]; }

	private:
		enum Layer { Composed, Static, LayerCount };
		bool CreateRestorePipeline(ID3D11Device *device);

		bool ready_ = false;
		int resolution_ = 0;
		bool passActive_ = false;
		ID3D11Texture2D *textures_[LayerCount] = {};
		ID3D11DepthStencilView *targets_[LayerCount][kSliceCount] = {};
		ID3D11ShaderResourceView *views_[LayerCount] = {};
		ID3D11VertexShader *restoreVertexShader_ = nullptr;
		ID3D11PixelShader *restorePixelShader_ = nullptr;
		ID3D11Buffer *restoreConstants_ = nullptr;
		ID3D11DepthStencilState *restoreDepthState_ = nullptr;
		ID3D11RasterizerState *restoreRasterizer_ = nullptr;
		ID3D11RenderTargetView *savedColorTarget_ = nullptr;
		ID3D11DepthStencilView *savedDepthTarget_ = nullptr;
		D3D11_VIEWPORT savedViewport_{};
		UINT savedViewportCount_ = 0;
	};
}
}
