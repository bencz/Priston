#include "render/backends/opengl/OpenGLVolumetricLight.h"
#include "render/CompiledShaders.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLShaders.h"

#include "core/diagnostics/Log.h"

namespace Priston
{
namespace Render
{
	OpenGLVolumetricLight::~OpenGLVolumetricLight()
	{
		Shutdown();
	}

	bool OpenGLVolumetricLight::Initialize(OpenGLRenderBackend *)
	{
		Shutdown();
		program_ = LinkOpenGLProgram(CompiledShaders::FullscreenVertex, CompiledShaders::VolumetricFragment,
			"volumetric light");
		glGenBuffers(1, &constantBuffer_);
		glGenSamplers(1, &sampler_);
		if(!program_ || !constantBuffer_ || !sampler_ || !CheckOpenGLUniformBlock(program_, "volumetric light",
			"VolumetricConstants", static_cast<GLint>(sizeof(VolumetricShaderConstants))))
		{
			Shutdown();
			return false;
		}
		glSamplerParameteri(sampler_, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glSamplerParameteri(sampler_, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glSamplerParameteri(sampler_, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glSamplerParameteri(sampler_, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glSamplerParameteri(sampler_, GL_TEXTURE_COMPARE_MODE, GL_NONE);
		glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, sizeof(VolumetricShaderConstants), nullptr, GL_STREAM_DRAW);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		return true;
	}

	void OpenGLVolumetricLight::Shutdown()
	{
		ReleaseTargets();
		if(program_) glDeleteProgram(program_);
		if(constantBuffer_) glDeleteBuffers(1, &constantBuffer_);
		if(sampler_) glDeleteSamplers(1, &sampler_);
		program_ = constantBuffer_ = sampler_ = 0;
	}

	void OpenGLVolumetricLight::ReleaseTargets()
	{
		if(framebuffers_[0]) glDeleteFramebuffers(2, framebuffers_);
		if(textures_[0]) glDeleteTextures(2, textures_);
		framebuffers_[0] = framebuffers_[1] = textures_[0] = textures_[1] = 0;
		width_ = height_ = 0;
	}

	bool OpenGLVolumetricLight::ResizeTargets(int width, int height)
	{
		if(width == width_ && height == height_ && framebuffers_[1])
			return true;
		ReleaseTargets();
		GLint activeTexture = 0, textureBinding = 0;
		glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
		glActiveTexture(GL_TEXTURE0);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &textureBinding);
		glGenTextures(2, textures_);
		glGenFramebuffers(2, framebuffers_);
		bool complete = true;
		for(unsigned int index = 0; complete && index < 2; ++index)
		{
			glBindTexture(GL_TEXTURE_2D, textures_[index]);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, index == 0 ? (width + 1) / 2 : width,
				index == 0 ? (height + 1) / 2 : height, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glBindFramebuffer(GL_FRAMEBUFFER, framebuffers_[index]);
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, textures_[index], 0);
			complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
		}
		glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(textureBinding));
		glActiveTexture(static_cast<GLenum>(activeTexture));
		if(!complete || glGetError() != GL_NO_ERROR)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL volumetric light targets %dx%d allocation failed", width, height);
			ReleaseTargets();
			return false;
		}
		width_ = width;
		height_ = height;
		return true;
	}

	GLuint OpenGLVolumetricLight::Apply(OpenGLRenderBackend *, OpenGLRenderBackend *context, GLuint scene, GLuint depth,
		const GLuint *cascades, int width, int height, VolumetricShaderConstants constants)
	{
		if(!Ready() || !scene || !depth || !cascades || !ResizeTargets(width, height))
			return 0;
		glDisable(GL_SCISSOR_TEST);
		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
		glDisable(GL_BLEND);
		glDisable(GL_CULL_FACE);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glBindVertexArray(context ? context->DefaultVertexArray() : 0);
		glUseProgram(program_);
		glBindBufferBase(GL_UNIFORM_BUFFER, 0, constantBuffer_);
		const GLuint inputs[6] = {scene, depth, textures_[0], cascades[0], cascades[1], cascades[2]};
		for(unsigned int pass = 0; pass < 2; ++pass)
		{
			constants.camera[3] = static_cast<float>(pass);
			glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
			glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(constants), &constants);
			glBindBuffer(GL_UNIFORM_BUFFER, 0);
			for(unsigned int unit = 0; unit < 6; ++unit)
			{
				glActiveTexture(GL_TEXTURE0 + unit);
				glBindTexture(GL_TEXTURE_2D, unit == 2 && pass == 0 ? 0 : inputs[unit]);
				glBindSampler(unit, sampler_);
			}
			glBindFramebuffer(GL_FRAMEBUFFER, framebuffers_[pass]);
			glViewport(0, 0, pass == 0 ? (width + 1) / 2 : width, pass == 0 ? (height + 1) / 2 : height);
			glDrawArrays(GL_TRIANGLES, 0, 3);
		}
		for(unsigned int unit = 0; unit < 6; ++unit)
		{
			glActiveTexture(GL_TEXTURE0 + unit);
			glBindTexture(GL_TEXTURE_2D, 0);
			glBindSampler(unit, 0);
		}
		glActiveTexture(GL_TEXTURE0);
		glUseProgram(0);
		return textures_[1];
	}
}
}
