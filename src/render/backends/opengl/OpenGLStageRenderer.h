#pragma once

#include <vector>

#include "render/resources/ConstantBufferCache.h"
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

		void Draw(
			OpenGLRenderBackend *context,
			const OpenGLMesh &mesh,
			const StageShaderConstants &constants,
			const FramePointLights &frameLights,
			const std::vector<WorldBatchState> &batches,
			bool depthWriteEnabled,
			const std::vector<OpenGLBatchTextureSet> *batchTextures = 0);

		// GPU-skinned draw: transforms each vertex by uBones[boneIndex] in the vertex
		// shader. 'palette' is boneCount * 16 floats (row-major; see
		// BuildBonePaletteMatrix). The actor resource owns a VAO with the immutable
		// SkinnedVertex/index-buffer input contract.
		void DrawSkinned(
			OpenGLRenderBackend *context,
			GLuint vertexArray,
			const std::vector<WorldBatchState> &batches,
			const float *palette,
			const ActorBoneLighting *boneLighting,
			int boneCount,
			const StageShaderConstants &constants,
			const FramePointLights &frameLights,
			const float worldAnchor[3],
			bool depthWriteEnabled,
			const std::vector<OpenGLBatchTextureSet> *batchTextures = 0);

		void SetShadowTextures(const GLuint *textures);
		void DrawShadow(OpenGLRenderBackend*, const OpenGLMesh& mesh,
			const StageShaderConstants& constants, const std::vector<ShadowBatchState>& batches,
			const std::vector<OpenGLBatchTextureSet>* textures = nullptr)
		{ DrawShadow(mesh, constants, batches, textures); }
		void DrawSkinnedShadow(OpenGLRenderBackend*, const OpenGLSkinnedGeometry& geometry,
			const std::vector<ShadowBatchState>& batches, const float* palette, int boneCount,
			const StageShaderConstants& constants, const std::vector<OpenGLBatchTextureSet>* textures = nullptr)
		{ DrawSkinnedShadow(geometry.vertexArray, batches, palette, boneCount, constants, textures); }
		void DrawSkinned(OpenGLRenderBackend* context, const OpenGLSkinnedGeometry& geometry,
			const std::vector<WorldBatchState>& batches, const float* palette,
			const ActorBoneLighting* lighting, int boneCount, const StageShaderConstants& constants,
			const FramePointLights& lights, const float anchor[3], bool depthWrite,
			const std::vector<OpenGLBatchTextureSet>* textures = nullptr)
		{ DrawSkinned(context, geometry.vertexArray, batches, palette, lighting, boneCount,
			constants, lights, anchor, depthWrite, textures); }
		void SetPointShadowTexture(GLuint texture) { pointShadowTexture_ = texture; }
		void DrawShadow(const OpenGLMesh &mesh,
			const StageShaderConstants &constants,
			const std::vector<ShadowBatchState> &shadowBatches,
			const std::vector<OpenGLBatchTextureSet> *batchTextures = nullptr);
		void DrawSkinnedShadow(GLuint vertexArray,
			const std::vector<ShadowBatchState> &shadowBatches, const float *palette,
			int boneCount, const StageShaderConstants &constants,
			const std::vector<OpenGLBatchTextureSet> *batchTextures = nullptr);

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
	  GLuint actorLightingBuffer_;
	  GLuint shadowProgram_;
	  GLuint skinnedShadowProgram_;
	  GLuint shadowTextures_[kDirectionalShadowCascadeCount] = {};
	  GLuint pointShadowTexture_ = 0;
	  GLuint shadowSampler_ = 0;

	  // Skinning program consumes the same StageConstants uniform block and the
	  // shared 128-matrix actor palette contract.
	  GLuint skinnedProgram_;
	};

}
}
