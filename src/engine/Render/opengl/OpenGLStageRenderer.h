#pragma once

#include <vector>

#include "Render/opengl/OpenGLHeaders.h"
#include "Render/opengl/OpenGLMesh.h"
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
			DWORD renderTime,
			bool depthWriteEnabled,
			const std::vector<OpenGLBatchTextureSet> *batchTextures = 0);

		// GPU-skinned draw: transforms each vertex by uBones[boneIndex] in the vertex
		// shader. 'palette' is boneCount * 16 floats (row-major; see
		// BuildBonePaletteMatrix). vertexBuffer/indexBuffer are GL buffer objects of
		// GLSkinnedVertex / unsigned int built by OpenGLActorResources.
		void DrawSkinned(
			OpenGLRenderBackend *context,
			GLuint vertexBuffer,
			GLuint indexBuffer,
			const std::vector<MeshBatch> &batches,
			const float *palette,
			const ActorBoneLighting *boneLighting,
			int boneCount,
			const StageShaderConstants &constants,
			const FramePointLights &frameLights,
			const float worldAnchor[3],
			DWORD renderTime,
			bool depthWriteEnabled,
			const std::vector<OpenGLBatchTextureSet> *batchTextures = 0);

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
		  // The shared matrix uses Direct3D's [0,1] depth convention. The GLSL
		  // vertex shaders remap it to OpenGL clip depth after projection, while
		  // CPU culling evaluates the original matrix directly.
		  if (!BatchIntersectsClip(batch, constants.worldViewProjection, true))
		  {
			  ++statistics_.rejectedBatches;
			  return false;
		  }
		  return true;
	  }

	  GLuint program_;
	  GLint positionAttribute_;
	  GLint colorAttribute_;
	  GLint texCoordAttributes_[kMaxMaterialTextureStages];
	  GLuint stageConstantsBuffer_;
	  GLuint bonePaletteBuffer_;
	  GLuint actorLightingBuffer_;

	  // Skinning program consumes the same StageConstants uniform block and the
	  // shared 128-matrix actor palette contract.
	  GLuint skinnedProgram_;
	  GLint skinnedPositionAttribute_;
	  GLint skinnedNormalAttribute_;
	  GLint skinnedBoneIndexAttribute_;
	  GLint skinnedTexCoordAttributes_[kMaxMaterialTextureStages];
	};

	// Vertex layout for GPU-skinned actors in the OpenGL backend. boneIndex remains
	// a float so the uploaded layout stays portable across the supported GL 3.3
	// drivers; the shader rounds it to the nearest integer before indexing.
	struct GLSkinnedVertex
	{
		float position[3];
		// xyz stores the unnormalized legacy normal in floating world units;
		// w is 1 for endpoint normals and 0 for the older vector representation.
		float normal[4];
		float boneIndex;
		float uv[kMaxMaterialTextureStages][2];
	};
}
}
