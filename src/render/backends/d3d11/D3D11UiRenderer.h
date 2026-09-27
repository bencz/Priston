#pragma once

#include <d3d11.h>
#include <vector>

#include "presentation/ui/UiDrawList.h"
#include "render/backends/d3d11/D3D11UiTextureCache.h"
#include "render/resources/ConstantBufferCache.h"
#include "render/shared/StreamDrawStatistics.h"
#include "render/shared/StreamRing.h"

namespace Priston
{
namespace Render
{
	// Screen-space 2D quad renderer for the HUD/UI. Draws alpha-blended textured (or
	// solid-colour) quads in pixel coordinates with depth off. Quads are batched by
	// texture and flushed on texture change / End. Drawn last each frame (after the 3D
	// + post passes) so the UI composites on top.
	class D3D11UiRenderer
	{
	public:
		D3D11UiRenderer();
		~D3D11UiRenderer();

		bool Initialize(ID3D11Device *device);
		void Shutdown();
		void ResetStatistics() { statistics_ = {}; }
		const StreamDrawStatistics& Statistics() const { return statistics_; }

		// Begin a UI pass: bind the pipeline state and set the pixel->NDC ortho for the
		// current backbuffer size. The caller must have the backbuffer RTV bound.
		void Begin(ID3D11DeviceContext *context, int width, int height);
		void SetBlendMode(UiBlendMode mode);
		void SetDepthMode(UiDepthMode mode);
		void SetAlphaRef(float alphaRef);
		void SetSamplingMode(UiSamplingMode mode);
		void SetAddressMode(UiAddressMode addressU, UiAddressMode addressV);
		// Append one quad. 'texture' null (or its SRV null) = solid-colour (the tint
		// only). Quads sharing a texture are coalesced into a single draw.
		void DrawQuad(const UiRect &dst, float u0, float v0, float u1, float v1, unsigned int rgba, const UiTexture *texture, float additive = 0.0f);
		void DrawTriangles(const UiSpriteVertex *vertices, size_t count, const UiTexture *texture);
		void End(ID3D11DeviceContext *context);

	private:
		StreamDrawStatistics statistics_{};
		struct UiConstants
		{
			float ortho[16];
			float useTexture;
			float alphaRef;
			float pad[2];
		};
		static_assert(sizeof(UiConstants) == 80,
			"UiConstants no longer matches the HLSL constant buffer");
		ConstantBufferCache<UiConstants> constantCache_;
		bool UpdateConstants(ID3D11DeviceContext *context, const UiConstants &data);
		void Flush(ID3D11DeviceContext *context);

		ID3D11VertexShader *vertexShader_;
		ID3D11PixelShader *pixelShader_;
		ID3D11InputLayout *inputLayout_;
		ID3D11Buffer *vertexBuffer_;
		ID3D11Buffer *constantBuffer_;
		ID3D11SamplerState *samplers_[2][3][3];
		ID3D11BlendState *blendStates_[7];
		ID3D11DepthStencilState *depthOff_;
		ID3D11DepthStencilState *depthRead_;
		ID3D11DepthStencilState *depthReadWrite_;
		ID3D11RasterizerState *rasterizer_;

		ID3D11DeviceContext *activeContext_;
		ID3D11ShaderResourceView *batchSrv_;
		bool batchHasSrv_;
		UiBlendMode blendMode_;
		UiDepthMode depthMode_;
		float alphaRef_;
		UiSamplingMode samplingMode_;
		UiAddressMode addressU_;
		UiAddressMode addressV_;
		std::vector<UiSpriteVertex> vertices_;
		int width_;
		int height_;
		StreamRing vertexRing_{2048 * 6};
	};
}
}
