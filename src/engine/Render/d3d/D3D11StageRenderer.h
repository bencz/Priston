#pragma once

#include <d3d11.h>
#include <vector>

#include "Render/d3d/D3D11Mesh.h"

namespace Priston
{
namespace Render
{
	using D3D11BatchTextureSet = BatchTextureSet<ID3D11ShaderResourceView *>;

	struct StageShaderConstants
	{
		float worldViewProjection[16];
		// Signed legacy Color_R/G/B/A adjustments, normalized by 255.
		float colorAdjustment[4];
		float fogColor[4];
		float fogParameters[4];
		float colorClipParameters[4];
		float colorClipTarget[4];
		float alphaRef;
		float padding[3];
		// xy=animated UV offset, z=stage enabled, w=D3DTOP operation.
		float textureStages[kMaxMaterialTextureStages][4];
	};

	// Maximum bone palette size for GPU-skinned actors. smPAT3D caps objects at
	// 128, so this covers any single actor's bone set.
	const int kMaxSkinningBones = 128;

	// Vertex format for GPU-skinned actors: object-space position + the palette
	// index of the bone that transforms it. The heavy per-vertex CPU WorldForm and
	// per-frame vertex-buffer upload are replaced by uploading just the bone palette.
	struct SkinnedVertex
	{
		float position[3];
		float normal[3];
		unsigned int boneIndex;
		short light[4];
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
			int boneCount,
			const StageShaderConstants &constants,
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
	};
}
}
