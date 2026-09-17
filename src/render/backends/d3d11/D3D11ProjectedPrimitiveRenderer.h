#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <d3d11.h>

#include "render/scene/ProjectedPrimitive.h"
#include "render/scene/DepthVisibility.h"
#include "render/backends/d3d11/D3D11UiTextureCache.h"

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
		void BeginFrame(std::uint64_t frameIndex);
		std::uint32_t IssuedVisibilityQueries() const { return issuedVisibilityQueries_; }
		DepthVisibilityRequest PrepareDepthVisibility(ID3D11DeviceContext *context,
			std::uint64_t key);
		void IssueDepthVisibility(ID3D11DeviceContext *context,
			const DepthVisibilityProbe &probe);
		void Draw(ID3D11DeviceContext *context, const ProjectedPrimitiveVertex *vertices,
			std::size_t count, const UiTexture *const *textures,
			const ProjectedPrimitiveState &state, UiBlendMode blendMode,
			UiDepthMode depthMode, float alphaRef, int width, int height,
			bool colorWriteEnabled = true);

	private:
		ID3D11VertexShader *vertexShader_ = nullptr;
		ID3D11PixelShader *pixelShader_ = nullptr;
		ID3D11InputLayout *inputLayout_ = nullptr;
		ID3D11Buffer *vertexBuffer_ = nullptr;
		ID3D11Buffer *constantBuffer_ = nullptr;
		ID3D11SamplerState *samplers_[2][3][3] = {};
		ID3D11BlendState *blendStates_[7] = {};
		ID3D11BlendState *colorWriteDisabledState_ = nullptr;
		ID3D11DepthStencilState *depthStates_[3] = {};
		ID3D11RasterizerState *singleSidedRasterizer_ = nullptr;
		ID3D11RasterizerState *twoSidedRasterizer_ = nullptr;
		ID3D11Device *device_ = nullptr;
		struct VisibilityQuery
		{
			ID3D11Query *object = nullptr;
			bool pending = false;
			bool scheduled = false;
			bool hasIssued = false;
			float coverage = 1.0f;
			float normalizationSamples = 1.0f;
			std::uint64_t lastIssuedFrame = 0;
			std::uint64_t lastUsedFrame = 0;
		};
		std::unordered_map<std::uint64_t, VisibilityQuery> visibilityQueries_;
		std::uint64_t frameIndex_ = 0;
		std::uint32_t issuedVisibilityQueries_ = 0;
	};
}
}
