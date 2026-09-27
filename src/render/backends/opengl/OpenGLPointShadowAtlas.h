#pragma once

#include "render/scene/PointShadow.h"
#include "render/backends/opengl/OpenGLHeaders.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;
	// Two depth arrays with one layer per light face: static stage depth and the
	// composed maps sampled by receivers. Faces are written only inside a pass.
	class OpenGLPointShadowAtlas
	{
	public:
		static constexpr unsigned int kSliceCount = kPointShadowLightCount * kPointShadowFaceCount;

		~OpenGLPointShadowAtlas();

		bool Initialize(OpenGLRenderBackend *, int resolution);
		void Shutdown();
		void BeginPass(OpenGLRenderBackend *);
		// Binds and clears the static face for stage casters.
		void BeginStaticFace(OpenGLRenderBackend *, unsigned int slot, unsigned int face);
		void CopyStaticFace(OpenGLRenderBackend *, unsigned int slot, unsigned int face);
		// Rewrites static depth into the composed face inside an NDC rectangle.
		// Binds its own program; stage-renderer passes must not span it.
		void RestoreStaticRect(OpenGLRenderBackend *, unsigned int slot, unsigned int face,
			const PointShadowRect &rect);
		void BindComposedFace(OpenGLRenderBackend *, unsigned int slot, unsigned int face);
		void EndPass(OpenGLRenderBackend *);

		bool Ready() const { return ready_; }
		int Resolution() const { return resolution_; }
		float TexelSize() const
		{
			return resolution_ > 0 ? 1.0f / static_cast<float>(resolution_) : 0.0f;
		}
		GLuint View() const { return textures_[Composed]; }

	private:
		enum Layer { Composed, Static, LayerCount };
		bool CreateRestoreProgram();

		bool ready_ = false;
		int resolution_ = 0;
		bool passActive_ = false;
		GLuint textures_[LayerCount] = {};
		GLuint framebuffers_[LayerCount][kSliceCount] = {};
		GLuint restoreProgram_ = 0;
		GLuint restoreVertexArray_ = 0;
		GLint restoreRect_ = -1;
		GLint restoreSlice_ = -1;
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
