#pragma once

#include <cstdint>

#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/shared/PassConstants.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;
	// Screen-space ambient occlusion and contact shadows of the camera depth:
	// two half-resolution RGBA16F targets (raw, filtered), allocated at first use.
	class OpenGLAmbientOcclusion
	{
	public:
		~OpenGLAmbientOcclusion();

		bool Initialize(OpenGLRenderBackend *backend);
		void Shutdown();
		// Evaluates and filters the occlusion of a width x height camera depth.
		// Bound framebuffers, viewport and scissor are restored.
		bool Resolve(OpenGLRenderBackend *device, OpenGLRenderBackend *context, GLuint depth,
			int width, int height, const AmbientOcclusionShaderConstants &constants);

		bool Ready() const { return occlusionProgram_ != 0; }
		// Filtered result (x ambient visibility, y sun visibility, z camera distance).
		GLuint View() const { return occlusionTextures_[1]; }
		std::uint64_t TargetTexels() const { return std::uint64_t(halfWidth_) * halfHeight_ * 2; }

	private:
		bool ResizeTargets(int width, int height);
		void ReleaseTargets();
		void DrawPass(GLuint program, GLuint framebuffer, GLuint source);

		int halfWidth_ = 0, halfHeight_ = 0;
		GLuint occlusionTextures_[2] = {}, occlusionFramebuffers_[2] = {};
		GLuint occlusionProgram_ = 0, filterProgram_ = 0, constantBuffer_ = 0;
	};
}
}
