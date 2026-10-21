#include "render/backends/opengl/OpenGLTemporalAntialiasing.h"
#include "render/CompiledShaders.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLShaders.h"

#include "core/diagnostics/Log.h"

namespace Priston
{
namespace Render
{
	OpenGLTemporalAntialiasing::~OpenGLTemporalAntialiasing()
	{
		Shutdown();
	}

	bool OpenGLTemporalAntialiasing::Initialize(OpenGLRenderBackend *)
	{
		Shutdown();
		program_ = LinkOpenGLProgram(CompiledShaders::FullscreenVertex, CompiledShaders::TemporalFragment,
			"temporal antialiasing");
		glGenBuffers(1, &constantBuffer_);
		glGenSamplers(1, &sampler_);
		if(!program_ || !constantBuffer_ || !sampler_ || !CheckOpenGLUniformBlock(program_, "temporal antialiasing",
			"TemporalConstants", static_cast<GLint>(sizeof(TemporalShaderConstants))))
		{
			Shutdown();
			return false;
		}
		glSamplerParameteri(sampler_, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glSamplerParameteri(sampler_, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glSamplerParameteri(sampler_, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glSamplerParameteri(sampler_, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, sizeof(TemporalShaderConstants), nullptr, GL_STREAM_DRAW);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		return true;
	}

	void OpenGLTemporalAntialiasing::Shutdown()
	{
		ReleaseTargets();
		if(program_) glDeleteProgram(program_);
		if(constantBuffer_) glDeleteBuffers(1, &constantBuffer_);
		if(sampler_) glDeleteSamplers(1, &sampler_);
		program_ = constantBuffer_ = sampler_ = 0;
	}

	void OpenGLTemporalAntialiasing::ReleaseTargets()
	{
		if(historyFramebuffers_[0] || historyFramebuffers_[1]) glDeleteFramebuffers(2, historyFramebuffers_);
		if(historyTextures_[0] || historyTextures_[1]) glDeleteTextures(2, historyTextures_);
		historyFramebuffers_[0] = historyFramebuffers_[1] = historyTextures_[0] = historyTextures_[1] = 0;
		width_ = height_ = 0;
		read_ = 0;
	}

	bool OpenGLTemporalAntialiasing::ResizeTargets(int width, int height)
	{
		if(width == width_ && height == height_ && historyFramebuffers_[1])
			return true;
		ReleaseTargets();
		GLint activeTexture = 0, textureBinding = 0;
		glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
		glActiveTexture(GL_TEXTURE0);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &textureBinding);
		glGenTextures(2, historyTextures_);
		glGenFramebuffers(2, historyFramebuffers_);
		bool complete = true;
		for(unsigned int index = 0; complete && index < 2; ++index)
		{
			glBindTexture(GL_TEXTURE_2D, historyTextures_[index]);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glBindFramebuffer(GL_FRAMEBUFFER, historyFramebuffers_[index]);
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, historyTextures_[index], 0);
			complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
		}
		glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(textureBinding));
		glActiveTexture(static_cast<GLenum>(activeTexture));
		if(!complete || glGetError() != GL_NO_ERROR)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL temporal history %dx%d allocation failed", width, height);
			ReleaseTargets();
			return false;
		}
		width_ = width;
		height_ = height;
		return true;
	}

	GLuint OpenGLTemporalAntialiasing::Resolve(OpenGLRenderBackend *, OpenGLRenderBackend *context, GLuint scene,
		GLuint motion, GLuint depth, int width, int height, const TemporalShaderConstants &constants)
	{
		if(!Ready() || !scene || !motion || !depth || !ResizeTargets(width, height))
			return 0;
		const int write = 1 - read_;
		glBindFramebuffer(GL_FRAMEBUFFER, historyFramebuffers_[write]);
		glViewport(0, 0, width, height);
		glDisable(GL_SCISSOR_TEST);
		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
		glDisable(GL_BLEND);
		glDisable(GL_CULL_FACE);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glBindVertexArray(context ? context->DefaultVertexArray() : 0);
		glUseProgram(program_);
		glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
		glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(constants), &constants);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		glBindBufferBase(GL_UNIFORM_BUFFER, 0, constantBuffer_);
		const GLuint inputs[4] = {scene, historyTextures_[read_], motion, depth};
		for(unsigned int unit = 0; unit < 4; ++unit)
		{
			glActiveTexture(GL_TEXTURE0 + unit);
			glBindTexture(GL_TEXTURE_2D, inputs[unit]);
			glBindSampler(unit, sampler_);
		}
		glDrawArrays(GL_TRIANGLES, 0, 3);
		for(unsigned int unit = 0; unit < 4; ++unit)
		{
			glActiveTexture(GL_TEXTURE0 + unit);
			glBindTexture(GL_TEXTURE_2D, 0);
			glBindSampler(unit, 0);
		}
		glActiveTexture(GL_TEXTURE0);
		glUseProgram(0);
		read_ = write;
		return historyTextures_[read_];
	}
}
}
