#pragma once

#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/shared/EnvironmentProbe.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;

	// Image-based lighting resources of one render system: the captured backdrop
	// (linear half-float cube with a full mip chain), its GGX-prefiltered specular cube, the
	// diffuse irradiance cube (alpha = mean backdrop luminance) and the split-sum
	// environment BRDF table.
	class OpenGLEnvironmentProbe
	{
	public:
		// OpenGL samples a face's first row as its top while framebuffers store the
		// bottom row first, so captures are rendered upside down.
		static constexpr bool kFacesBottomUp = true;

		OpenGLEnvironmentProbe() = default;
		OpenGLEnvironmentProbe(const OpenGLEnvironmentProbe &) = delete;
		OpenGLEnvironmentProbe &operator=(const OpenGLEnvironmentProbe &) = delete;
		~OpenGLEnvironmentProbe() { Shutdown(); }

		// depth adds a depth buffer to the capture, for world geometry (local
		// reflection probes); backdrops draw without one, in submission order.
		bool Initialize(OpenGLRenderBackend *device, bool depth = false);
		void Shutdown();
		bool Ready() const { return program_ != 0; }
		// Saves the framebuffer, viewport and scissor test that Filter restores.
		void BeginCapture(OpenGLRenderBackend *context);
		// Binds one face of the capture cube, cleared to the color, as the only target.
		void BeginFace(OpenGLRenderBackend *context, unsigned face, const float clearColor[4]);
		// Builds the capture mips and filters them into the specular and irradiance cubes.
		void Filter(OpenGLRenderBackend *context);
		// Ends a capture that does not filter yet (one face of an amortized capture).
		void EndCapture(OpenGLRenderBackend *context);

		GLuint Specular() const { return specular_; }
		GLuint Irradiance() const { return irradiance_; }
		GLuint Brdf() const { return brdf_; }

	private:
		void Pass(GLuint target, unsigned mip, int size, unsigned face, float roughness, float pass);

		GLuint capture_ = 0, specular_ = 0, irradiance_ = 0, brdf_ = 0;
		GLuint framebuffer_ = 0;
		GLuint depth_ = 0;
		GLuint program_ = 0;
		GLuint constants_ = 0;
		unsigned captureMips_ = 0;
		GLint savedFramebuffer_ = 0;
		GLint savedViewport_[4] = {};
		GLboolean savedScissor_ = GL_FALSE;
	};
}
}
