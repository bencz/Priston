#pragma once

#include <array>
#include <vector>

#include "render/scene/RenderMesh.h"
#include "render/backends/opengl/OpenGLHeaders.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;
	class OpenGLShadowMap
	{
	public:
		~OpenGLShadowMap();

		// Each cascade owns a square map of its own size (at least 256).
		bool Initialize(const std::array<int, kDirectionalShadowCascadeCount> &resolutions);
		bool Initialize(int resolution) { return Initialize({resolution, resolution, resolution}); }
		bool Initialize(OpenGLRenderBackend*, const std::array<int, kDirectionalShadowCascadeCount> &resolutions)
		{
			return Initialize(resolutions);
		}
		bool Initialize(OpenGLRenderBackend*, int resolution) { return Initialize(resolution); }
		void Shutdown();
		void BeginCascade(unsigned int cascade);
		void EndCascades();
		void BeginCascade(OpenGLRenderBackend*, unsigned int cascade) { BeginCascade(cascade); }
		void EndCascades(OpenGLRenderBackend*) { EndCascades(); }

		bool Ready() const { return ready_; }
		int Resolution(unsigned int cascade = 0) const
		{
			return cascade < kDirectionalShadowCascadeCount ? resolutions_[cascade] : 0;
		}
		float TexelSize(unsigned int cascade = 0) const
		{
			const int resolution = Resolution(cascade);
			return resolution > 0 ? 1.0f / static_cast<float>(resolution) : 0.0f;
		}
		const GLuint *DepthTextures() const { return depthTextures_; }
		const GLuint *DepthResources() const { return depthTextures_; }
		// Copies one cascade's depth (rows as stored, square); stalls the GPU, for
		// tests and render evidence only.
		bool ReadDepth(OpenGLRenderBackend *, unsigned int cascade, std::vector<float> &depth, int &size) const;

	private:
		bool ready_ = false;
		std::array<int, kDirectionalShadowCascadeCount> resolutions_{};
		bool passActive_ = false;
		GLuint depthTextures_[kDirectionalShadowCascadeCount] = {};
		GLuint framebuffers_[kDirectionalShadowCascadeCount] = {};
		GLint savedDrawFramebuffer_ = 0;
		GLint savedReadFramebuffer_ = 0;
		GLint savedDrawBuffer_ = GL_BACK;
		GLint savedReadBuffer_ = GL_BACK;
		GLint savedViewport_[4] = {};
		GLint savedVertexArray_ = 0;
		GLboolean savedScissorEnabled_ = GL_FALSE;
		GLint savedScissorBox_[4] = {};
	};
}
}
