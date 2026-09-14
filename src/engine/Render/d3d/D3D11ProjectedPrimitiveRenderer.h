#pragma once

#include <cstddef>
#include <d3d11.h>

#include "Render/ProjectedPrimitive.h"
#include "Render/d3d/D3D11UiTextureCache.h"

namespace Priston
{
namespace Render
{
	class D3D11ProjectedPrimitiveRenderer
	{
	public:
		D3D11ProjectedPrimitiveRenderer();
		~D3D11ProjectedPrimitiveRenderer();

		bool Initialize(ID3D11Device *device);
		void Shutdown();
		void Draw(ID3D11DeviceContext *context, const ProjectedPrimitiveVertex *vertices,
			std::size_t count, const UiTexture *const *textures,
			const ProjectedPrimitiveState &state, UiBlendMode blendMode,
			UiDepthMode depthMode, float alphaRef, int width, int height);

	private:
		ID3D11VertexShader *vertexShader_ = nullptr;
		ID3D11PixelShader *pixelShader_ = nullptr;
		ID3D11InputLayout *inputLayout_ = nullptr;
		ID3D11Buffer *vertexBuffer_ = nullptr;
		ID3D11Buffer *constantBuffer_ = nullptr;
		ID3D11SamplerState *samplers_[2][3][3] = {};
		ID3D11BlendState *blendStates_[7] = {};
		ID3D11DepthStencilState *depthStates_[3] = {};
		ID3D11RasterizerState *singleSidedRasterizer_ = nullptr;
		ID3D11RasterizerState *twoSidedRasterizer_ = nullptr;
	};
}
}
