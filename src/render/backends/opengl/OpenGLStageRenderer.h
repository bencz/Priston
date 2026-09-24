#pragma once

#include <unordered_map>

#include <vector>

#include "render/resources/ConstantBufferCache.h"
#include "render/shared/SkinningPaletteCache.h"
#include "render/scene/ClipVolume.h"

#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/backends/opengl/OpenGLMesh.h"
#include "render/backends/opengl/OpenGLSkinnedGeometry.h"
#include "render/scene/ShadowBatchState.h"
#include "render/scene/WorldBatchState.h"
#include "platform/Platform.h"

namespace Priston
{
namespace Render
{
	using OpenGLBatchTextureSet = BatchTextureSet<GLuint>;

	class OpenGLStageRenderer
	{
	public:
		OpenGLStageRenderer();
		~OpenGLStageRenderer();

		bool Initialize(OpenGLRenderBackend *device);
		void Shutdown();
		// Start after retiring the previous frame's submissions, before replay.
		void BeginFrame() noexcept { paletteCache_.BeginFrame(); }

		void Draw(
			OpenGLRenderBackend *context,
			const OpenGLMesh &mesh,
			const StageShaderConstants &constants,
			const FramePointLights &frameLights,
			const std::vector<WorldBatchState> &batches,
			bool depthWriteEnabled,
			const std::vector<OpenGLBatchTextureSet> *batchTextures = 0);

		// Native GPU deformation blends up to four column-major palette entries
		// per vertex. Normal matrices contain inverse-transpose rows. The actor
		// resource owns the immutable SkinnedVertex/index-buffer VAO contract.
		void DrawSkinned(
			OpenGLRenderBackend *context,
			GLuint vertexArray,
			const std::vector<WorldBatchState> &batches,
			const float *palette,
			const ActorNormalMatrix *normalMatrices,
			int boneCount,
			const StageShaderConstants &constants,
			const FramePointLights &frameLights,
			const float worldAnchor[3],
			bool depthWriteEnabled,
			const std::vector<OpenGLBatchTextureSet> *batchTextures = 0,
			std::uint64_t poseRevision = 0);

		void SetShadowTextures(const GLuint *textures);
		void DrawShadow(OpenGLRenderBackend*, const OpenGLMesh& mesh,
			const StageShaderConstants& constants, const std::vector<ShadowBatchState>& batches,
			const std::vector<OpenGLBatchTextureSet>* textures = nullptr,
			const std::vector<ShadowBatchGroup>* groups = nullptr)
		{ DrawShadow(mesh, constants, batches, textures, groups); }
		void DrawSkinnedShadow(OpenGLRenderBackend*, const OpenGLSkinnedGeometry& geometry,
			const std::vector<ShadowBatchState>& batches, const float* palette, int boneCount,
			const StageShaderConstants& constants, const std::vector<OpenGLBatchTextureSet>* textures = nullptr,
			std::uint64_t poseRevision = 0, const std::vector<ShadowBatchGroup>* groups = nullptr)
		{ DrawSkinnedShadow(geometry.vertexArray, batches, palette, boneCount, constants, textures, poseRevision, groups); }
		void DrawSkinned(OpenGLRenderBackend* context, const OpenGLSkinnedGeometry& geometry,
			const std::vector<WorldBatchState>& batches, const float* palette,
			const ActorNormalMatrix* lighting, int boneCount, const StageShaderConstants& constants,
			const FramePointLights& lights, const float anchor[3], bool depthWrite,
			const std::vector<OpenGLBatchTextureSet>* textures = nullptr, std::uint64_t poseRevision = 0)
		{ DrawSkinned(context, geometry.vertexArray, batches, palette, lighting, boneCount,
			constants, lights, anchor, depthWrite, textures, poseRevision); }
		void SetPointShadowTexture(GLuint texture) { pointShadowTexture_ = texture; }
		void DrawShadow(const OpenGLMesh &mesh,
			const StageShaderConstants &constants,
			const std::vector<ShadowBatchState> &shadowBatches,
			const std::vector<OpenGLBatchTextureSet> *batchTextures = nullptr,
			const std::vector<ShadowBatchGroup>* groups = nullptr);
		void DrawSkinnedShadow(GLuint vertexArray,
			const std::vector<ShadowBatchState> &shadowBatches, const float *palette,
			int boneCount, const StageShaderConstants &constants,
			const std::vector<OpenGLBatchTextureSet> *batchTextures = nullptr,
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
	  std::array<GLuint, SkinningPaletteCache::Capacity> framePaletteBuffers_{};
	  GLuint PrepareSkinningPalette(const float* palette, int boneCount, std::uint64_t poseRevision);
	  std::unordered_map<unsigned, GLuint> assetSamplers_;
	  bool BindAssetSamplers(const MaterialDescriptor &, GLuint *boundSamplers = nullptr);
	  void UpdateStageConstants(const StageShaderConstants &data);
	  bool VisibleBatch(const MeshBatch &batch, const ClipVolume &clipVolume)
	  {
		  ++statistics_.testedBatches;
		  // The shared matrix uses Direct3D's [0,1] depth convention. The GLSL
		  // vertex shaders remap it to OpenGL clip depth after projection, while
		  // CPU culling evaluates the original matrix directly.
		  if (!clipVolume.Intersects(batch))
		  {
			  ++statistics_.rejectedBatches;
			  return false;
		  }
		  return true;
	  }

	  GLuint program_;
	  GLuint stageConstantsBuffer_;
	  GLuint bonePaletteBuffer_;
	  GLuint actorNormalsBuffer_;
	  GLuint shadowProgram_;
	  GLuint skinnedShadowProgram_;
	  GLuint shadowTextures_[kDirectionalShadowCascadeCount] = {};
	  GLuint pointShadowTexture_ = 0;
	  GLuint shadowSampler_ = 0;

	  // Skinning program consumes the same StageConstants uniform block and the
	  // shared 256-matrix actor palette contract.
	  GLuint skinnedProgram_;
	};

}
}
