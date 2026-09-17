#pragma once

#include <d3d11.h>
#include <vector>
#include <memory>
#include "render/scene/SkinnedBounds.h"
#include "render/backends/d3d11/D3D11SkinnedGeometry.h"

#include "render/backends/d3d11/D3D11Mesh.h"
#include "render/backends/d3d11/D3D11StageRenderer.h"
#include "render/backends/d3d11/D3D11TextureCache.h"

namespace Priston
{
namespace Render
{
	class D3D11ActorResources
	{
	public:
		D3D11ActorResources();

		D3D11ActorResources(const D3D11ActorResources &) = delete;
		D3D11ActorResources &operator=(const D3D11ActorResources &) = delete;

		bool Update(
			ID3D11Device *device,
			ID3D11DeviceContext *context,
			smPAT3D &pattern,
			const PatternObjectSelection &selection,
			const POINT3D &position,
			const POINT3D &angle,
			const POINT3D &lightDirection,
			SMotionStEndInfo *frameInfo,
			smPAT3D *talkPattern,
			DWORD renderTime,
			D3D11TextureCache *textureCache);
		bool UpdateFixedPattern(
			ID3D11Device *device,
			ID3D11DeviceContext *context,
			smPAT3D &pattern,
			const POINT3D &lightDirection,
			DWORD renderTime,
			D3D11TextureCache *textureCache);
		bool UpdateStageObject(
			ID3D11Device *device,
			ID3D11DeviceContext *context,
			smSTAGE_OBJ3D &stageObject,
			const POINT3D &lightDirection,
			DWORD renderTime,
			D3D11TextureCache *textureCache);

		void Shutdown();
		bool UpdateDeformed(ID3D11Device *device, ID3D11DeviceContext *context, const ActorFrameMesh &mesh, DWORD renderTime, D3D11TextureCache *textureCache);

		const D3D11Mesh &Mesh() const { return mesh_; }
		const std::vector<D3D11BatchTextureSet> &BatchTextures() const { return batchTextures_; }
		bool HasMesh() const { return !mesh_.Empty() || skinned_; }

		// GPU-skinned actor accessors (valid when IsSkinned()). The static geometry
		// is uploaded once; compact transform and lighting palettes change per draw.
		std::shared_ptr<const D3D11SkinnedGeometry> CaptureSkinnedGeometry() const { return skinnedGeometry_; }
		bool IsSkinned() const { return skinned_; }
		ID3D11Buffer *SkinnedVertexBuffer() const { return skinnedVertexBuffer_; }
		ID3D11Buffer *SkinnedIndexBuffer() const { return skinnedIndexBuffer_; }
		const std::vector<MeshBatch> &SkinnedBatches() const { return skinnedBatches_; }
		const float *PaletteData() const { return paletteData_.empty() ? 0 : &paletteData_[0]; }
		const ActorBoneLighting *BoneLightingData() const { return boneLighting_.empty() ? 0 : boneLighting_.data(); }
		int BoneCount() const { return (int)bones_.size(); }

		// Visual scale of the model about its anchor (a boss is > 1.0). Folded into the
		// bone palette each frame, so GPU skinning scales the mesh. Set before Update().
		void SetRenderScale(float scale) { renderScale_ = scale; }

	private:
	  void ReleaseSkinnedGeometry();
	  std::shared_ptr<D3D11SkinnedGeometry> skinnedGeometry_;
	  D3D11TextureCache *textureOwner_ = nullptr;
	  bool UpdateTextures(ID3D11Device *device, ID3D11DeviceContext *context, const std::vector<MeshBatch> &batches, DWORD renderTime, D3D11TextureCache *textureCache, bool initializeAll);
	  void MarkDirty();
	  bool BuildSkinnedStatic(ID3D11Device *device, smPAT3D &pattern,
		  const PatternObjectSelection &selection);
	  void GatherPalette(smPAT3D &pattern, const POINT3D &position, const POINT3D &angle,
		  const POINT3D &lightDirection, SMotionStEndInfo *frameInfo, smPAT3D *talkPattern);

	  D3D11Mesh mesh_;
	  ActorFrameMesh frameMesh_;
	  std::vector<D3D11BatchTextureSet> batchTextures_;
	  std::vector<ResolvedBatchTextureSet> resolvedTextures_;
	  std::vector<size_t> animatedBatchIndices_;
	  smPAT3D *lastPattern_;
	  int lastFrame_;
	  POINT3D lastPosition_;
	  POINT3D lastAngle_;
	  POINT3D lastLightDirection_;
	  DWORD lastFrameInfoStart_;
	  DWORD lastFrameInfoEnd_;

	  // GPU skinning state (used by the animated-actor Update path).
	  bool skinned_;
	  ID3D11Buffer *skinnedVertexBuffer_;
	  ID3D11Buffer *skinnedIndexBuffer_;
	  unsigned int skinnedIndexCount_;
	  std::vector<MeshBatch> skinnedBatches_;
	  SkinnedBounds skinnedBounds_;
	  std::vector<smOBJ3D *> bones_;
	  std::vector<float> paletteData_;
	  std::vector<ActorBoneLighting> boneLighting_;
	  float renderScale_ = 1.0f;
	  smPAT3D *skinnedPattern_;
	  smPAT3D *cpuPattern_ = nullptr;
	  PatternObjectSelection topologySelection_{};
	  bool topologySelectionValid_ = false;
	  bool paletteOverflow_ = false;
	  float lastRenderScale_ = 1.0f;
	};
}
}
