#pragma once

#include <unordered_map>

#include <d3d11.h>
#include <vector>

#include "render/resources/ConstantBufferCache.h"
#include "render/shared/SkinningPaletteCache.h"
#include "render/scene/ClipVolume.h"

#include "render/backends/d3d11/D3D11Mesh.h"
#include "render/backends/d3d11/D3D11SkinnedGeometry.h"
#include "render/scene/ShadowBatchState.h"
#include "render/scene/WorldBatchState.h"

namespace Priston
{
namespace Render
{
	using D3D11BatchTextureSet = BatchTextureSet<ID3D11ShaderResourceView *>;

	class D3D11StageRenderer
	{
	public:
		D3D11StageRenderer();
		~D3D11StageRenderer();

		bool Initialize(ID3D11Device *device);
		void Shutdown();
		// Start after retiring the previous frame's submissions, before replay.
		void BeginFrame() noexcept { paletteCache_.BeginFrame(); }

		void Draw(
			ID3D11DeviceContext *context,
			const D3D11Mesh &mesh,
			const StageShaderConstants &constants,
			const FramePointLights &frameLights,
			const std::vector<WorldBatchState> &batches,
			bool depthWriteEnabled,
			const std::vector<D3D11BatchTextureSet> *batchTextures = 0);

		// Native GPU deformation blends up to four palette entries per vertex.
		// Palette bytes are the transpose of the native column-vector matrices
		// under HLSL row-major compilation; normalMatrices stores inverse-transpose rows.
		void DrawSkinned(
			ID3D11DeviceContext *context,
			ID3D11Buffer *vertexBuffer,
			ID3D11Buffer *indexBuffer,
			const std::vector<WorldBatchState> &batches,
			const float *palette,
			const ActorNormalMatrix *normalMatrices,
			int boneCount,
			const StageShaderConstants &constants,
			const FramePointLights &frameLights,
			const float worldAnchor[3],
			bool depthWriteEnabled,
			const std::vector<D3D11BatchTextureSet> *batchTextures = 0,
			std::uint64_t poseRevision = 0);

		void SetShadowTextures(ID3D11ShaderResourceView *const *views);
		void DrawSkinnedShadow(ID3D11DeviceContext* context, const D3D11SkinnedGeometry& geometry,
			const std::vector<ShadowBatchState>& batches, const float* palette, int boneCount,
			const StageShaderConstants& constants, const std::vector<D3D11BatchTextureSet>* textures = nullptr,
			std::uint64_t poseRevision = 0, const std::vector<ShadowBatchGroup>* groups = nullptr)
		{ DrawSkinnedShadow(context, geometry.vertexBuffer, geometry.indexBuffer,
			batches, palette, boneCount, constants, textures, poseRevision, groups); }
		void DrawSkinned(ID3D11DeviceContext* context, const D3D11SkinnedGeometry& geometry,
			const std::vector<WorldBatchState>& batches, const float* palette,
			const ActorNormalMatrix* lighting, int boneCount, const StageShaderConstants& constants,
			const FramePointLights& lights, const float anchor[3], bool depthWrite,
			const std::vector<D3D11BatchTextureSet>* textures = nullptr, std::uint64_t poseRevision = 0)
		{ DrawSkinned(context, geometry.vertexBuffer, geometry.indexBuffer, batches,
			palette, lighting, boneCount, constants, lights, anchor, depthWrite, textures, poseRevision); }
		void SetPointShadowTexture(ID3D11ShaderResourceView *view) { pointShadowView_ = view; }
		void DrawShadow(ID3D11DeviceContext *context, const D3D11Mesh &mesh,
			const StageShaderConstants &constants,
			const std::vector<ShadowBatchState> &shadowBatches,
			const std::vector<D3D11BatchTextureSet> *batchTextures = nullptr,
			const std::vector<ShadowBatchGroup>* groups = nullptr);
		void DrawSkinnedShadow(ID3D11DeviceContext *context,
			ID3D11Buffer *vertexBuffer, ID3D11Buffer *indexBuffer,
			const std::vector<ShadowBatchState> &shadowBatches, const float *palette,
			int boneCount, const StageShaderConstants &constants,
			const std::vector<D3D11BatchTextureSet> *batchTextures = nullptr,
			std::uint64_t poseRevision = 0, const std::vector<ShadowBatchGroup>* groups = nullptr);

		const DrawStatistics &Statistics() const
		{
			return statistics_;
		}
		void ResetStatistics()
		{
			statistics_ = DrawStatistics();
		}
		void RecordShadowCascadeUpdate() { ++statistics_.shadowCascadesUpdated; }

	private:
	  DrawStatistics statistics_;
	  ConstantBufferCache<StageShaderConstants> constantCache_;
	  SkinningPaletteCache paletteCache_;
	  std::array<ID3D11Buffer*, SkinningPaletteCache::Capacity> framePaletteBuffers_{};
	  ID3D11Buffer* PrepareSkinningPalette(ID3D11DeviceContext* context, const float* palette,
		  int boneCount, std::uint64_t poseRevision);
	  std::unordered_map<unsigned, ID3D11SamplerState *> assetSamplers_;
	  bool BindAssetSamplers(ID3D11DeviceContext *, const MaterialDescriptor &);
	  bool UpdateStageConstants(ID3D11DeviceContext *context, const StageShaderConstants &data);
	  bool VisibleBatch(const MeshBatch &batch, const ClipVolume &clipVolume)
	  {
		  ++statistics_.testedBatches;
		  if (!clipVolume.Intersects(batch))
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
		ID3D11BlendState *blendStates_[static_cast<int>(BlendMode::Count)];
		ID3D11DepthStencilState *depthWriteState_;
		ID3D11DepthStencilState *depthReadState_;
		ID3D11VertexShader *skinnedVertexShader_;
		ID3D11InputLayout *skinnedInputLayout_;
		ID3D11Buffer *paletteBuffer_;
		ID3D11Buffer *actorNormalsBuffer_;
		ID3D11ShaderResourceView *shadowViews_[kDirectionalShadowCascadeCount] = {};
		ID3D11ShaderResourceView *pointShadowView_ = nullptr;
		ID3D11SamplerState *shadowSampler_;
		ID3D11VertexShader *shadowVertexShader_;
		ID3D11VertexShader *skinnedShadowVertexShader_;
		ID3D11PixelShader *shadowPixelShader_;
		ID3D11InputLayout *shadowInputLayout_;
		ID3D11InputLayout *skinnedShadowInputLayout_;
		ID3D11RasterizerState *shadowRasterizerState_;
		ID3D11BlendState *shadowBlendState_;
	};
}
}
