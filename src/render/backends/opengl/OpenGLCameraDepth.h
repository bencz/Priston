#pragma once

#include <cstdint>

#include "render/backends/opengl/OpenGLHeaders.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;
	// Single-sample camera depth of the opaque scene (32-bit float) and, for
	// temporal antialiasing, the screen motion of its surfaces (RG16F, target
	// UV, current minus previous). Targets follow the scene size at first use.
	class OpenGLCameraDepth
	{
	public:
		~OpenGLCameraDepth();

		void Shutdown();
		// Saves the bound framebuffers, viewport and scissor, then binds and clears
		// the depth (and the motion target when motion is set) of a width x height scene.
		bool Begin(OpenGLRenderBackend *device, OpenGLRenderBackend *context, int width, int height, bool motion);
		void End(OpenGLRenderBackend *context);

		GLuint DepthView() const { return depthTexture_; }
		GLuint MotionView() const { return motionTexture_; }
		int Width() const { return width_; }
		int Height() const { return height_; }
		std::uint64_t TargetTexels() const
		{
			return std::uint64_t(width_) * height_ * (motionTexture_ ? 2 : 1);
		}

	private:
		bool ResizeTargets(int width, int height, bool motion);
		void ReleaseTargets();

		int width_ = 0, height_ = 0;
		bool passActive_ = false;
		GLuint depthTexture_ = 0, motionTexture_ = 0;
		GLuint depthFramebuffer_ = 0, motionFramebuffer_ = 0;
		GLint savedDrawFramebuffer_ = 0, savedReadFramebuffer_ = 0;
		GLint savedViewport_[4] = {};
		GLboolean savedScissorEnabled_ = GL_FALSE;
	};
}
}
