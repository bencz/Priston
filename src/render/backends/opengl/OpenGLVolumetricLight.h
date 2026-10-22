#pragma once

#include <cstdint>

#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/shared/PassConstants.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;
	// Volumetric sunlight (volumetric.frag): half-resolution in-scattering
	// (RGBA16F, alpha the depth it was evaluated at) and the full-resolution
	// scene with the light added.
	class OpenGLVolumetricLight
	{
	public:
		~OpenGLVolumetricLight();

		bool Initialize(OpenGLRenderBackend *backend);
		void Shutdown();
		// Returns the scene with the scattered light, or zero when targets cannot be
		// allocated. Bound state is the caller's.
		GLuint Apply(OpenGLRenderBackend *device, OpenGLRenderBackend *context, GLuint scene, GLuint depth,
			const GLuint *cascades, int width, int height, VolumetricShaderConstants constants);

		bool Ready() const { return program_ != 0; }
		std::uint64_t TargetTexels() const
		{
			return std::uint64_t(width_) * height_ + 3 * std::uint64_t((width_ + 1) / 2) * ((height_ + 1) / 2);
		}

	private:
		bool ResizeTargets(int width, int height);
		void ReleaseTargets();

		int width_ = 0, height_ = 0;
		// 0 this frame's march, 1 the composed scene, 2 and 3 the history.
		GLuint textures_[4] = {}, framebuffers_[4] = {};
		unsigned int historyRead_ = 2;
		bool historyValid_ = false;
		// Cascade depth textures compare by default; these reads fetch depth.
		GLuint program_ = 0, constantBuffer_ = 0, sampler_ = 0;
	};
}
}
