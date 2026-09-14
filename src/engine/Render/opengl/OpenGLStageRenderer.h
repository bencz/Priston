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

	struct StageShaderConstants
	{
		float worldViewProjection[16];
		// Signed legacy Color_R/G/B/A adjustments, normalized by 255.
		float colorAdjustment[4];
		float fogColor[4];
		// x=enabled, y=start, z=1/(end-start), w=reserved.
		float fogParameters[4];
		// Original GeomVertex2D distance-color fade (SetColorZclip).
		// x=enabled, y=start distance, z=level per world unit, w=reserved.
		float colorClipParameters[4];
		float colorClipTarget[4];
		float alphaRef;
		float padding[3];
		// xy=animated UV offset, z=stage enabled, w=D3DTOP operation.
		float textureStages[kMaxMaterialTextureStages][4];
	};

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
