#pragma once

#include <cstdint>

#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/shared/PassConstants.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;
	// Temporal antialiasing resolve (temporal.frag): two full-resolution RGBA16F
	// histories, the one written this frame becomes the composition's scene.
	class OpenGLTemporalAntialiasing
	{
	public:
		~OpenGLTemporalAntialiasing();

		bool Initialize(OpenGLRenderBackend *backend);
		void Shutdown();
		// Blends the resolved scene into the history; returns the new history, or
		// zero when targets cannot be allocated. Bound state is the caller's.
		GLuint Resolve(OpenGLRenderBackend *device, OpenGLRenderBackend *context, GLuint scene, GLuint motion,
			GLuint depth, int width, int height, const TemporalShaderConstants &constants);

		bool Ready() const { return program_ != 0; }
		// The latest resolved history: the previous frame until this frame resolves.
		GLuint HistoryView() const { return historyTextures_[read_]; }
		int Width() const { return width_; }
		int Height() const { return height_; }
		std::uint64_t TargetTexels() const { return std::uint64_t(width_) * height_ * 2; }

	private:
		bool ResizeTargets(int width, int height);
		void ReleaseTargets();

		int width_ = 0, height_ = 0;
		int read_ = 0;
		GLuint historyTextures_[2] = {}, historyFramebuffers_[2] = {};
		GLuint program_ = 0, constantBuffer_ = 0, sampler_ = 0;
	};
}
}
