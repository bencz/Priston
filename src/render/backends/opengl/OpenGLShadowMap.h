#pragma once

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

		bool Initialize(int resolution, bool pointAtlas = false);
		bool Initialize(OpenGLRenderBackend*, int resolution, bool pointAtlas = false)
		{ return Initialize(resolution, pointAtlas); }
		void Shutdown();
		void BeginCascade(unsigned int cascade);
		void EndCascades();
		void SetPointFace(unsigned int light, unsigned int face);
		void BeginCascade(OpenGLRenderBackend*, unsigned int cascade) { BeginCascade(cascade); }
		void EndCascades(OpenGLRenderBackend*) { EndCascades(); }
		void SetPointFace(OpenGLRenderBackend*, unsigned int light, unsigned int face) { SetPointFace(light, face); }

		bool Ready() const { return ready_; }
		int Resolution() const { return resolution_; }
		float TexelSize() const
		{
			return resolution_ > 0 ? 1.0f / static_cast<float>(resolution_) : 0.0f;
		}
		const GLuint *DepthTextures() const { return depthTextures_; }
		const GLuint *DepthResources() const { return depthTextures_; }

	private:
		bool ready_ = false;
		int resolution_ = 0;
		bool pointAtlas_ = false;
		bool passActive_ = false;
		GLuint depthTextures_[kDirectionalShadowCascadeCount] = {};
		GLuint framebuffers_[kPointShadowLightCount] = {};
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
