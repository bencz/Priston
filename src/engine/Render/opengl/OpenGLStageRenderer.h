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
	  GLint worldViewProjectionUniform_;
	  GLint colorAdjustmentUniform_;
	  GLint fogColorUniform_;
	  GLint fogParametersUniform_;
	  GLint colorClipParametersUniform_;
	  GLint colorClipTargetUniform_;
	  GLint pointLightPositionRangeUniform_;
	  GLint pointLightColorUniform_;
	  GLint pointLightParametersUniform_;
	  GLint textureUniforms_[kMaxMaterialTextureStages];
	  GLint textureStageUniforms_[kMaxMaterialTextureStages];
	  GLint alphaRefUniform_;

	  // Skinning program (mirrors the fields above plus the bone palette).
	  GLuint skinnedProgram_;
	  GLint skinnedPositionAttribute_;
	  GLint skinnedBoneIndexAttribute_;
	  GLint skinnedColorAttribute_;
	  GLint skinnedTexCoordAttributes_[kMaxMaterialTextureStages];
	  GLint skinnedWvpUniform_;
	  GLint skinnedColorAdjustmentUniform_;
	  GLint skinnedFogColorUniform_;
	  GLint skinnedFogParametersUniform_;
	  GLint skinnedColorClipParametersUniform_;
	  GLint skinnedColorClipTargetUniform_;
	  GLint skinnedPointLightPositionRangeUniform_;
	  GLint skinnedPointLightColorUniform_;
	  GLint skinnedPointLightParametersUniform_;
	  GLint skinnedTextureUniforms_[kMaxMaterialTextureStages];
	  GLint skinnedTextureStageUniforms_[kMaxMaterialTextureStages];
	  GLint skinnedAlphaRefUniform_;
	  GLint skinnedBonesUniform_;
	};

	// Max bone palette for the OpenGL skinning shader (GLSL 330 uniform mat4 array).
	// 64 mat4 = 1024 uniform floats, comfortably within desktop GL limits and far
	// above any single Priston actor's bone count.
	const int kOpenGLMaxBones = 64;

	// Vertex layout for GPU-skinned actors in the OpenGL backend. boneIndex remains
	// a float so the uploaded layout stays portable across the supported GL 3.3
	// drivers; the shader rounds it to the nearest integer before indexing.
	struct GLSkinnedVertex
	{
		float position[3];
		float normal[3];
		float boneIndex;
		short light[4];
		float uv[kMaxMaterialTextureStages][2];
	};
}
}
