#pragma once

#include <d3d11.h>
#include <vector>

#include "Render/d3d/D3D11Mesh.h"

namespace Priston
{
namespace Render
{
	using D3D11BatchTextureSet = BatchTextureSet<ID3D11ShaderResourceView *>;

	// Vertex format for GPU-skinned actors: object-space position, source normal
	// and the palette index of the transforming bone. Per-vertex CPU WorldForm and
	// dynamic vertex uploads are replaced by compact transform and light palettes.
	struct SkinnedVertex
	{
		float position[3];
		// xyz stores the unnormalized legacy normal in floating world units;
		// w selects endpoint (1) or vector (0) normal encoding.
		float normal[4];
		unsigned int boneIndex;
		float uv[kMaxMaterialTextureStages][2];
	};

	class D3D11StageRenderer
	{
	public:
		D3D11StageRenderer();
		~D3D11StageRenderer();

		bool Initialize(ID3D11Device *device);
		void Shutdown();

		void Draw(
			ID3D11DeviceContext *context,
			const D3D11Mesh &mesh,
			const StageShaderConstants &constants,
			const FramePointLights &frameLights,
			DWORD renderTime,
			bool depthWriteEnabled,
			const std::vector<D3D11BatchTextureSet> *batchTextures = 0);

		// GPU-skinned draw: transforms each vertex by palette[boneIndex] in the
		// vertex shader. 'palette' is boneCount row-major float4x4 matrices.
		void DrawSkinned(
			ID3D11DeviceContext *context,
			ID3D11Buffer *vertexBuffer,
			ID3D11Buffer *indexBuffer,
			const std::vector<MeshBatch> &batches,
			const float *palette,
			const ActorBoneLighting *boneLighting,
			int boneCount,
			const StageShaderConstants &constants,
			const FramePointLights &frameLights,
			const float worldAnchor[3],
			DWORD renderTime,
			bool depthWriteEnabled,
			const std::vector<D3D11BatchTextureSet> *batchTextures = 0);

		const DrawStatistics &Statistics() const
		{
			return statistics_;
		}
		void ResetStatistics()
		{
			statistics_ = DrawStatistics();
		}

	private:
	  DrawStatistics statistics_;
	  bool VisibleBatch(const MeshBatch &batch, const StageShaderConstants &constants)
	  {
		  ++statistics_.testedBatches;
		  if (!BatchIntersectsClip(batch, constants.worldViewProjection, true))
		  {
			  ++statistics_.rejectedBatches;
			  return false;
		  }
		  return true;
	  }

		ID3D11VertexShader *vertexShader_;
		ID3D11PixelShader *pixelShader_;
		ID3D11InputLayout *inputLayout_;
		ID3D11Buffer *constantBuffer_;
		ID3D11SamplerState *sampler_;
		ID3D11RasterizerState *singleSidedRasterizerState_;
		ID3D11RasterizerState *twoSidedRasterizerState_;
		ID3D11BlendState *blendStates_[7];
		ID3D11DepthStencilState *depthWriteState_;
		ID3D11DepthStencilState *depthReadState_;
		ID3D11VertexShader *skinnedVertexShader_;
		ID3D11InputLayout *skinnedInputLayout_;
		ID3D11Buffer *paletteBuffer_;
		ID3D11Buffer *actorLightingBuffer_;
	};
}
}
