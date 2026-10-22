#pragma once

#include <cstdint>

#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/shared/PassConstants.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;
	// Velocity motion blur (motion_blur.frag): per-pixel blur vector and view
	// depth (RGBA16F), row maxima (RG16F, one texel per tile column and pixel
	// row), tile and neighbourhood maxima (RG16F, one texel per tile) and the
	// full-resolution RGBA16F result.
	class OpenGLMotionBlur
	{
	public:
		~OpenGLMotionBlur();

		bool Initialize(OpenGLRenderBackend *backend);
		void Shutdown();
		// Blurs color by the camera depth's motion; returns the result, or zero
		// when targets cannot be allocated. Bound state is the caller's.
		GLuint Apply(OpenGLRenderBackend *device, OpenGLRenderBackend *context, GLuint color, GLuint motion,
			GLuint depth, int width, int height, int tileSize, MotionBlurShaderConstants constants);

		bool Ready() const { return program_ != 0; }
		std::uint64_t TargetTexels() const
		{
			return std::uint64_t(width_) * height_ * 2 + std::uint64_t(tileWidth_) * height_ +
				std::uint64_t(tileWidth_) * tileHeight_ * 2;
		}

	private:
		bool ResizeTargets(int width, int height, int tileSize);
		void ReleaseTargets();

		int width_ = 0, height_ = 0, tileSize_ = 0, tileWidth_ = 0, tileHeight_ = 0;
		static constexpr unsigned int kPasses = 5;
		GLuint textures_[kPasses] = {}, framebuffers_[kPasses] = {};
		GLuint program_ = 0, constantBuffer_ = 0;
	};
}
}
