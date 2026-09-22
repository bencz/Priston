#pragma once
#include "render/shared/VisibilityQueries.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

#include "render/scene/ProjectedPrimitive.h"
#include "render/shared/StreamDrawStatistics.h"
#include "render/scene/DepthVisibility.h"
#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/backends/opengl/OpenGLUiTextureCache.h"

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
		void ResetStatistics() { statistics_ = {}; }
		const StreamDrawStatistics& Statistics() const { return statistics_; }
		void BeginFrame(std::uint64_t frameIndex);
		std::uint32_t IssuedVisibilityQueries() const { return issuedVisibilityQueries_; }
		DepthVisibilityRequest PrepareDepthVisibility(OpenGLRenderBackend *context, std::uint64_t key);
		void IssueDepthVisibility(OpenGLRenderBackend *context, const DepthVisibilityProbe &probe);
		void Draw(OpenGLRenderBackend *context, const ProjectedPrimitiveVertex *vertices,
			std::size_t count, const UiTexture *const *textures,
			const ProjectedPrimitiveState &state, UiBlendMode blendMode,
			UiDepthMode depthMode, float alphaRef, int width, int height);

	private:
		StreamDrawStatistics statistics_{};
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
		GLint outlineColorUniform_ = -1;
		GLint outlineUniform_ = -1;
		GLint alphaRefUniform_ = -1;
		GLint textureUniforms_[kMaxMaterialTextureStages] = {};
		GLint materialLayerUniforms_[kMaxMaterialTextureStages] = {};
        struct VisibilityQuery : VisibilityQueryState
        {
			GLuint object = 0;
		};
		std::unordered_map<std::uint64_t, VisibilityQuery> visibilityQueries_;
		std::uint64_t frameIndex_ = 0;
		std::uint32_t issuedVisibilityQueries_ = 0;
	};
}
}
