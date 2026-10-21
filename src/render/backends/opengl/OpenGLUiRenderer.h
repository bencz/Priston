#pragma once

#include <vector>

#include "presentation/ui/UiDrawList.h"
#include "render/resources/ConstantBufferCache.h"
#include "render/shared/PassConstants.h"
#include "render/shared/StreamDrawStatistics.h"
#include "render/shared/StreamRing.h"
#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/backends/opengl/OpenGLUiTextureCache.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;

	// OpenGL mirror of D3D11UiRenderer: screen-space alpha-blended 2D quads, depth off,
	// batched by texture. Same public surface so ModernRenderSystem drives both backends
	// identically through the Modern* typedefs.
	class OpenGLUiRenderer
	{
	public:
		OpenGLUiRenderer();
		~OpenGLUiRenderer();

		bool Initialize(OpenGLRenderBackend *device);
		void Shutdown();
		void ResetStatistics() { statistics_ = {}; }
		const StreamDrawStatistics& Statistics() const { return statistics_; }

		// linearOutput: the pass draws inside the linear HDR scene, not over the
		// presented image.
		void Begin(OpenGLRenderBackend *context, int width, int height, bool linearOutput = false);
		void SetBlendMode(UiBlendMode mode);
		void SetDepthMode(UiDepthMode mode);
		void SetAlphaRef(float alphaRef);
		void SetSamplingMode(UiSamplingMode mode);
		void SetAddressMode(UiAddressMode addressU, UiAddressMode addressV);
		void DrawQuad(const UiRect &dst, float u0, float v0, float u1, float v1, unsigned int rgba, const UiTexture *texture, float additive = 0.0f);
		void DrawTriangles(const UiSpriteVertex *vertices, size_t count, const UiTexture *texture);
		void End(OpenGLRenderBackend *context);

	private:
		StreamDrawStatistics statistics_{};
		void Flush();
		void UploadConstants();

		GLuint program_;
		GLuint vertexArray_;
		GLuint vertexBuffer_;
		GLuint constantBuffer_;
		GLuint samplers_[2][3][3];
		UiShaderConstants constants_{};
		ConstantBufferCache<UiShaderConstants> constantCache_;

		bool active_;
		GLuint batchTexture_;
		bool batchHasTexture_;
		UiBlendMode blendMode_;
		UiDepthMode depthMode_;
		float alphaRef_;
		UiSamplingMode samplingMode_;
		UiAddressMode addressU_;
		UiAddressMode addressV_;
		std::vector<UiSpriteVertex> vertices_;
		int width_;
		int height_;
		StreamRing vertexRing_{2048 * 6};
	};
}
}
