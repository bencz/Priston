#pragma once

#include <cstddef>

#include "Render/ProjectedPrimitive.h"
#include "Render/opengl/OpenGLHeaders.h"
#include "Render/opengl/OpenGLUiTextureCache.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;

	class OpenGLProjectedPrimitiveRenderer
	{
	public:
		OpenGLProjectedPrimitiveRenderer();
		~OpenGLProjectedPrimitiveRenderer();

		bool Initialize(OpenGLRenderBackend *device);
		void Shutdown();
		void Draw(OpenGLRenderBackend *context, const ProjectedPrimitiveVertex *vertices,
			std::size_t count, const UiTexture *const *textures,
			const ProjectedPrimitiveState &state, UiBlendMode blendMode,
			UiDepthMode depthMode, float alphaRef, int width, int height);

	private:
		GLuint program_ = 0;
		GLuint vertexArray_ = 0;
		GLuint vertexBuffer_ = 0;
		GLuint samplers_[2][3][3] = {};
		GLint positionAttribute_ = -1;
		GLint rhwAttribute_ = -1;
		GLint diffuseAttribute_ = -1;
		GLint specularAttribute_ = -1;
		GLint fogColorAttribute_ = -1;
		GLint fogAmountAttribute_ = -1;
		GLint uvAttributes_[kMaxMaterialTextureStages] = {};
		GLint orthoUniform_ = -1;
		GLint textureFactorUniform_ = -1;
		GLint alphaRefUniform_ = -1;
		GLint textureUniforms_[kMaxMaterialTextureStages] = {};
		GLint colorStateUniforms_[kMaxMaterialTextureStages] = {};
		GLint alphaStateUniforms_[kMaxMaterialTextureStages] = {};
	};
}
}
