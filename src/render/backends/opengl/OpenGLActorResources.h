#pragma once

#include <vector>
#include <memory>
#include "render/scene/SkinnedBounds.h"
#include "render/backends/opengl/OpenGLSkinnedGeometry.h"

#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/backends/opengl/OpenGLMesh.h"
#include "render/backends/opengl/OpenGLStageRenderer.h"
#include "render/backends/opengl/OpenGLTextureCache.h"

namespace Priston
{
namespace Render
{
	class OpenGLActorResources
	{
	public:
		OpenGLActorResources();

		OpenGLActorResources(const OpenGLActorResources &) = delete;
		OpenGLActorResources &operator=(const OpenGLActorResources &) = delete;

		void Shutdown();
		bool UpdateDeformed(OpenGLRenderBackend *device, OpenGLRenderBackend *context, const ActorFrameMesh &mesh, DWORD renderTime, OpenGLTextureCache *textureCache);
		bool Update(
			OpenGLRenderBackend *device,
			OpenGLRenderBackend *context,
			smPAT3D &pattern,
			const PatternObjectSelection &selection,
			const POINT3D &position,
			const POINT3D &angle,
			const POINT3D &lightDirection,
			SMotionStEndInfo *frameInfo,
			smPAT3D *talkPattern,
			DWORD renderTime,
			OpenGLTextureCache *textureCache);
		bool UpdateFixedPattern(
			OpenGLRenderBackend *device,
			OpenGLRenderBackend *context,
			smPAT3D &pattern,
			const POINT3D &lightDirection,
			DWORD renderTime,
			OpenGLTextureCache *textureCache);
		bool UpdateStageObject(
			OpenGLRenderBackend *device,
			OpenGLRenderBackend *context,
			smSTAGE_OBJ3D &stageObject,
			const POINT3D &lightDirection,
			DWORD renderTime,
			OpenGLTextureCache *textureCache);

		const OpenGLMesh &Mesh() const { return mesh_; }
		const std::vector<OpenGLBatchTextureSet> &BatchTextures() const { return batchTextures_; }
		bool HasMesh() const { return !mesh_.Empty() || skinned_; }

		// GPU-skinned actor accessors (valid when IsSkinned()).
		std::shared_ptr<const OpenGLSkinnedGeometry> CaptureSkinnedGeometry() const { return skinnedGeometry_; }
		bool IsSkinned() const { return skinned_; }
		GLuint SkinnedVertexBuffer() const { return skinnedVertexBuffer_; }
		GLuint SkinnedIndexBuffer() const { return skinnedIndexBuffer_; }
		GLuint SkinnedVertexArray() const { return skinnedVertexArray_; }
		const std::vector<MeshBatch> &SkinnedBatches() const { return skinnedBatches_; }
		const float *PaletteData() const { return paletteData_.empty() ? 0 : &paletteData_[0]; }
		const ActorBoneLighting *BoneLightingData() const { return boneLighting_.empty() ? 0 : boneLighting_.data(); }
		int BoneCount() const { return (int)bones_.size(); }

		// Visual scale of the model about its anchor (a boss is > 1.0). Folded into the
		// bone palette each frame, so GPU skinning scales the mesh. Set before Update().
		void SetRenderScale(float scale) { renderScale_ = scale; }

	private:
	  void ReleaseSkinnedGeometry();
	  std::shared_ptr<OpenGLSkinnedGeometry> skinnedGeometry_;
	  OpenGLTextureCache *textureOwner_ = nullptr;
	  bool UpdateTextures(OpenGLRenderBackend *device, OpenGLRenderBackend *context, const std::vector<MeshBatch> &batches, DWORD renderTime, OpenGLTextureCache *textureCache, bool initializeAll);
	  void MarkDirty();
	  bool BuildSkinnedStatic(smPAT3D &pattern, const PatternObjectSelection &selection);
	  void GatherPalette(smPAT3D &pattern, const POINT3D &position, const POINT3D &angle,
		  const POINT3D &lightDirection, SMotionStEndInfo *frameInfo, smPAT3D *talkPattern);

	  OpenGLMesh mesh_;
	  ActorFrameMesh frameMesh_;
	  smPAT3D *lastPattern_;
	  int lastFrame_;
	  POINT3D lastPosition_;
	  POINT3D lastAngle_;
	  POINT3D lastLightDirection_;
	  DWORD lastFrameInfoStart_;
	  DWORD lastFrameInfoEnd_;
	  std::vector<OpenGLBatchTextureSet> batchTextures_;
	  std::vector<ResolvedBatchTextureSet> resolvedTextures_;
	  std::vector<size_t> animatedBatchIndices_;

	  // GPU skinning state (animated-actor Update path).
	  bool skinned_;
	  GLuint skinnedVertexArray_;
	  GLuint skinnedVertexBuffer_;
	  GLuint skinnedIndexBuffer_;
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
