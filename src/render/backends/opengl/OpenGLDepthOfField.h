#pragma once

#include <cstdint>

#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/shared/PassConstants.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;
	// Depth of field (depth_of_field.frag): the half-resolution copy, tile and
	// neighbourhood maxima (RG16F), background and foreground layers (half
	// resolution) and the full-resolution result, all RGBA16F unless noted.
	class OpenGLDepthOfField
	{
	public:
		~OpenGLDepthOfField();

		bool Initialize(OpenGLRenderBackend *backend);
		void Shutdown();
		// Returns color focused by the camera depth, or zero when targets cannot
		// be allocated. Bound state is the caller's.
		GLuint Apply(OpenGLRenderBackend *device, OpenGLRenderBackend *context, GLuint color, GLuint depth,
			int width, int height, int tileSize, DepthOfFieldShaderConstants constants);

		bool Ready() const { return program_ != 0; }
		std::uint64_t TargetTexels() const;

	private:
		static constexpr unsigned int kTargets = 6;
		bool ResizeTargets(int width, int height, int tileSize);
		void ReleaseTargets();

		int width_ = 0, height_ = 0, tileSize_ = 0;
		int sizes_[kTargets][2] = {};
		GLuint textures_[kTargets] = {}, framebuffers_[kTargets] = {};
		GLuint program_ = 0, constantBuffer_ = 0;
	};
}
}
