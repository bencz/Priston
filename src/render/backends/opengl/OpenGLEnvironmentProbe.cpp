#include "render/backends/opengl/OpenGLEnvironmentProbe.h"
#include "render/CompiledShaders.h"
#include "render/backends/opengl/OpenGLShaders.h"
#include "render/shared/PassConstants.h"

#include "core/diagnostics/Log.h"

#ifndef GL_TEXTURE_CUBE_MAP_SEAMLESS
#define GL_TEXTURE_CUBE_MAP_SEAMLESS 0x884F
#endif

namespace
{
	void AllocateCube(GLuint texture, int size, unsigned mips, GLint format, GLenum type)
	{
		glBindTexture(GL_TEXTURE_CUBE_MAP, texture);
		for (unsigned mip = 0; mip < mips; ++mip)
			for (unsigned face = 0; face < 6; ++face)
				glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, static_cast<GLint>(mip), format,
					size >> mip, size >> mip, 0, GL_RGBA, type, nullptr);
		glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, mips > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
		glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_BASE_LEVEL, 0);
		glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAX_LEVEL, static_cast<GLint>(mips - 1));
	}
}

namespace Priston
{
namespace Render
{
	bool OpenGLEnvironmentProbe::Initialize(OpenGLRenderBackend *, bool depth)
	{
		Shutdown();
		captureMips_ = 1;
		for (int size = kEnvironmentCubeSize; size > 1; size /= 2) ++captureMips_;
		// Filtering reads across face edges instead of clamping at them.
		glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
		GLuint textures[4] = {};
		glGenTextures(4, textures);
		capture_ = textures[0];
		specular_ = textures[1];
		irradiance_ = textures[2];
		brdf_ = textures[3];
		AllocateCube(capture_, kEnvironmentCubeSize, captureMips_, GL_RGBA16F, GL_HALF_FLOAT);
		AllocateCube(specular_, kEnvironmentCubeSize, kEnvironmentSpecularMips, GL_RGBA16F, GL_HALF_FLOAT);
		AllocateCube(irradiance_, kEnvironmentIrradianceSize, 1, GL_RGBA16F, GL_HALF_FLOAT);
		const auto table = BuildEnvironmentBrdf(kEnvironmentBrdfSize);
		glBindTexture(GL_TEXTURE_2D, brdf_);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16F, kEnvironmentBrdfSize, kEnvironmentBrdfSize, 0, GL_RG, GL_HALF_FLOAT,
			table.data());
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glBindTexture(GL_TEXTURE_2D, 0);
		glGenFramebuffers(1, &framebuffer_);
		if (depth)
		{
			glGenRenderbuffers(1, &depth_);
			glBindRenderbuffer(GL_RENDERBUFFER, depth_);
			glRenderbufferStorageMultisample(GL_RENDERBUFFER, 0, GL_DEPTH_COMPONENT32F, kEnvironmentCubeSize, kEnvironmentCubeSize);
			glBindRenderbuffer(GL_RENDERBUFFER, 0);
		}

		program_ = LinkOpenGLProgram(CompiledShaders::FullscreenVertex, CompiledShaders::EnvironmentFragment, "environment");
		glGenBuffers(1, &constants_);
		if (constants_)
		{
			glBindBuffer(GL_UNIFORM_BUFFER, constants_);
			glBufferData(GL_UNIFORM_BUFFER, sizeof(EnvironmentShaderConstants), nullptr, GL_STREAM_DRAW);
			glBindBuffer(GL_UNIFORM_BUFFER, 0);
		}
		const bool ok = program_ && framebuffer_ && constants_ &&
			CheckOpenGLUniformBlock(program_, "environment", "EnvironmentConstants", sizeof(EnvironmentShaderConstants)) &&
			glGetError() == GL_NO_ERROR;
		if (!ok)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL environment probe initialization failed; ambient stays uniform");
			Shutdown();
		}
		return ok;
	}

	void OpenGLEnvironmentProbe::Shutdown()
	{
		const GLuint textures[4] = {capture_, specular_, irradiance_, brdf_};
		if (capture_ || specular_ || irradiance_ || brdf_) glDeleteTextures(4, textures);
		if (framebuffer_) glDeleteFramebuffers(1, &framebuffer_);
		if (depth_) glDeleteRenderbuffers(1, &depth_);
		depth_ = 0;
		if (program_) glDeleteProgram(program_);
		if (constants_) glDeleteBuffers(1, &constants_);
		capture_ = specular_ = irradiance_ = brdf_ = framebuffer_ = program_ = constants_ = 0;
		captureMips_ = 0;
	}

	void OpenGLEnvironmentProbe::BeginCapture(OpenGLRenderBackend *)
	{
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &savedFramebuffer_);
		glGetIntegerv(GL_VIEWPORT, savedViewport_);
		savedScissor_ = glIsEnabled(GL_SCISSOR_TEST);
		glDisable(GL_SCISSOR_TEST);
	}

	void OpenGLEnvironmentProbe::BeginFace(OpenGLRenderBackend *, unsigned face, const float clearColor[4])
	{
		glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + face % 6, capture_, 0);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_);
		glViewport(0, 0, kEnvironmentCubeSize, kEnvironmentCubeSize);
		glClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
		glDepthMask(GL_TRUE);
		glClearDepth(1.0);
		glClear(GL_COLOR_BUFFER_BIT | (depth_ ? GL_DEPTH_BUFFER_BIT : 0));
	}

	void OpenGLEnvironmentProbe::EndCapture(OpenGLRenderBackend *)
	{
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, 0);
		glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(savedFramebuffer_));
		glViewport(savedViewport_[0], savedViewport_[1], savedViewport_[2], savedViewport_[3]);
		if (savedScissor_) glEnable(GL_SCISSOR_TEST);
	}

	void OpenGLEnvironmentProbe::Pass(GLuint target, unsigned mip, int size, unsigned face, float roughness, float pass)
	{
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, target,
			static_cast<GLint>(mip));
		glViewport(0, 0, size, size);
		const EnvironmentShaderConstants constants{{static_cast<float>(face), roughness, static_cast<float>(captureMips_), pass},
			{static_cast<float>(size), static_cast<float>(kEnvironmentCubeSize), 0.0f, 0.0f}};
		glBindBuffer(GL_UNIFORM_BUFFER, constants_);
		glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(constants), &constants);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}

	void OpenGLEnvironmentProbe::Filter(OpenGLRenderBackend *)
	{
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_CUBE_MAP, capture_);
		glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
		glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
		// Filter passes write smaller mips: only the capture has depth.
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, 0);
		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
		glDisable(GL_BLEND);
		glDisable(GL_CULL_FACE);
		glUseProgram(program_);
		glBindBufferBase(GL_UNIFORM_BUFFER, 0, constants_);
		for (unsigned mip = 0; mip < kEnvironmentSpecularMips; ++mip)
			for (unsigned face = 0; face < 6; ++face)
				Pass(specular_, mip, kEnvironmentCubeSize >> mip, face,
					static_cast<float>(mip) / (kEnvironmentSpecularMips - 1), 0.0f);
		for (unsigned face = 0; face < 6; ++face)
			Pass(irradiance_, 0, kEnvironmentIrradianceSize, face, 0.0f, 1.0f);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
		glUseProgram(0);
		glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
		glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(savedFramebuffer_));
		glViewport(savedViewport_[0], savedViewport_[1], savedViewport_[2], savedViewport_[3]);
		if (savedScissor_) glEnable(GL_SCISSOR_TEST);
		glDepthMask(GL_TRUE);
		glEnable(GL_DEPTH_TEST);
	}
}
}
