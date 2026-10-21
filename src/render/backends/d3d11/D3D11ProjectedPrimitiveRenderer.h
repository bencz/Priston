#pragma once
#include "render/shared/VisibilityQueries.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <d3d11.h>

#include "render/scene/ProjectedPrimitive.h"
#include "render/resources/ConstantBufferCache.h"
#include "render/shared/ProjectedMaterial.h"
#include "render/shared/ProjectedPassBindings.h"
#include "render/shared/StreamDrawStatistics.h"
#include "render/shared/StreamRing.h"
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
		void ResetStatistics() { statistics_ = {}; }
		const StreamDrawStatistics& Statistics() const { return statistics_; }
		void BeginFrame(std::uint64_t frameIndex);
		std::uint32_t IssuedVisibilityQueries() const { return issuedVisibilityQueries_; }
		DepthVisibilityRequest PrepareDepthVisibility(ID3D11DeviceContext *context,
			std::uint64_t key);
		void IssueDepthVisibility(ID3D11DeviceContext *context,
			const DepthVisibilityProbe &probe);
		// Until EndPass no other renderer may use the context.
		void BeginPass() noexcept { bindings_.BeginPass(); }
		// True while the scene target stores linear light (HDR composition).
		void SetSceneLinear(bool linear) { sceneLinear_ = linear; }
		void EndPass(ID3D11DeviceContext *context);
		void Draw(ID3D11DeviceContext *context, const ProjectedPrimitiveVertex *vertices,
			std::size_t count, const UiTexture *const *textures,
			const ProjectedPrimitiveState &state, UiBlendMode blendMode,
			UiDepthMode depthMode, float alphaRef, int width, int height,
			bool colorWriteEnabled = true);

	private:
		void ReleaseTextures(ID3D11DeviceContext *context);

		StreamDrawStatistics statistics_{};
		bool sceneLinear_ = false;
		ProjectedPassBindings<ID3D11ShaderResourceView *, ID3D11SamplerState *> bindings_;
		ConstantBufferCache<ProjectedShaderConstants> constantCache_;
		StreamRing vertexRing_{65535};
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
        struct VisibilityQuery : VisibilityQueryState
        {
			ID3D11Query *object = nullptr;
		};
		std::unordered_map<std::uint64_t, VisibilityQuery> visibilityQueries_;
		std::uint64_t frameIndex_ = 0;
		std::uint32_t issuedVisibilityQueries_ = 0;
	};
}
}
