#include "render/backends/opengl/OpenGLEnvironmentProbe.h"
#include "priston_render_shaders.h"

#include "core/diagnostics/Log.h"

#ifndef GL_TEXTURE_CUBE_MAP_SEAMLESS
#define GL_TEXTURE_CUBE_MAP_SEAMLESS 0x884F
#endif

namespace
{
	GLuint CompileStage(GLenum type, const char *source)
	{
		const GLuint shader = glCreateShader(type);
		if (!shader) return 0;
		glShaderSource(shader, 1, &source, nullptr);
		glCompileShader(shader);
		GLint compiled = GL_FALSE;
		glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
		if (compiled == GL_TRUE) return shader;
		char log[4096] = {};
		glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
		Log::getInstance()->output(LOG_ERROR, "OpenGL environment shader compile failed: %s", log);
		glDeleteShader(shader);
		return 0;
	}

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
	bool OpenGLEnvironmentProbe::Initialize(OpenGLRenderBackend *)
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
		AllocateCube(capture_, kEnvironmentCubeSize, captureMips_, GL_SRGB8_ALPHA8, GL_UNSIGNED_BYTE);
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

		const GLuint vertex = CompileStage(GL_VERTEX_SHADER, EmbeddedShaders::opengl_filter_vertex);
		const GLuint fragment = CompileStage(GL_FRAGMENT_SHADER, EmbeddedShaders::opengl_environment_fragment);
		if (vertex && fragment)
		{
			program_ = glCreateProgram();
			glAttachShader(program_, vertex);
			glAttachShader(program_, fragment);
			glLinkProgram(program_);
			GLint linked = GL_FALSE;
			glGetProgramiv(program_, GL_LINK_STATUS, &linked);
			if (linked != GL_TRUE)
			{
				char log[4096] = {};
				glGetProgramInfoLog(program_, sizeof(log), nullptr, log);
				Log::getInstance()->output(LOG_ERROR, "OpenGL environment program link failed: %s", log);
				glDeleteProgram(program_);
				program_ = 0;
			}
		}
		if (vertex) glDeleteShader(vertex);
		if (fragment) glDeleteShader(fragment);
		if (program_)
		{
			sourceCube_ = glGetUniformLocation(program_, "uSourceCube");
			parameters_ = glGetUniformLocation(program_, "uParameters");
			sizes_ = glGetUniformLocation(program_, "uSizes");
		}
		const bool ok = program_ && framebuffer_ && sourceCube_ >= 0 && parameters_ >= 0 && sizes_ >= 0 &&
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
		if (program_) glDeleteProgram(program_);
		capture_ = specular_ = irradiance_ = brdf_ = framebuffer_ = program_ = 0;
		sourceCube_ = parameters_ = sizes_ = -1;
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
		glViewport(0, 0, kEnvironmentCubeSize, kEnvironmentCubeSize);
		glClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
		glClear(GL_COLOR_BUFFER_BIT);
	}

	void OpenGLEnvironmentProbe::Pass(GLuint target, unsigned mip, int size, unsigned face, float roughness, float pass)
	{
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, target,
			static_cast<GLint>(mip));
		glViewport(0, 0, size, size);
		glUniform4f(parameters_, static_cast<float>(face), roughness, static_cast<float>(captureMips_), pass);
		glUniform4f(sizes_, static_cast<float>(size), static_cast<float>(kEnvironmentCubeSize), 0.0f, 0.0f);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}

	void OpenGLEnvironmentProbe::Filter(OpenGLRenderBackend *)
	{
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_CUBE_MAP, capture_);
		glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
		glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
		glDisable(GL_BLEND);
		glDisable(GL_CULL_FACE);
		glUseProgram(program_);
		glUniform1i(sourceCube_, 0);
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
