#include "render/backends/opengl/OpenGLMotionBlur.h"
#include "render/CompiledShaders.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLShaders.h"

#include "core/diagnostics/Log.h"

namespace Priston
{
namespace Render
{
	OpenGLMotionBlur::~OpenGLMotionBlur()
	{
		Shutdown();
	}

	bool OpenGLMotionBlur::Initialize(OpenGLRenderBackend *)
	{
		Shutdown();
		program_ = LinkOpenGLProgram(CompiledShaders::FullscreenVertex, CompiledShaders::MotionBlurFragment,
			"motion blur");
		glGenBuffers(1, &constantBuffer_);
		if(!program_ || !constantBuffer_ || !CheckOpenGLUniformBlock(program_, "motion blur", "MotionBlurConstants",
			static_cast<GLint>(sizeof(MotionBlurShaderConstants))))
		{
			Shutdown();
			return false;
		}
		glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, sizeof(MotionBlurShaderConstants), nullptr, GL_STREAM_DRAW);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		return true;
	}

	void OpenGLMotionBlur::Shutdown()
	{
		ReleaseTargets();
		if(program_) glDeleteProgram(program_);
		if(constantBuffer_) glDeleteBuffers(1, &constantBuffer_);
		program_ = constantBuffer_ = 0;
	}

	void OpenGLMotionBlur::ReleaseTargets()
	{
		if(framebuffers_[0]) glDeleteFramebuffers(kPasses, framebuffers_);
		if(textures_[0]) glDeleteTextures(kPasses, textures_);
		for(unsigned int index = 0; index < kPasses; ++index)
			framebuffers_[index] = textures_[index] = 0;
		width_ = height_ = tileSize_ = tileWidth_ = tileHeight_ = 0;
	}

	bool OpenGLMotionBlur::ResizeTargets(int width, int height, int tileSize)
	{
		if(width == width_ && height == height_ && tileSize == tileSize_ && framebuffers_[kPasses - 1])
			return true;
		ReleaseTargets();
		const int tileWidth = (width + tileSize - 1) / tileSize, tileHeight = (height + tileSize - 1) / tileSize;
		GLint activeTexture = 0, textureBinding = 0;
		glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
		glActiveTexture(GL_TEXTURE0);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &textureBinding);
		glGenTextures(kPasses, textures_);
		glGenFramebuffers(kPasses, framebuffers_);
		bool complete = true;
		for(unsigned int index = 0; complete && index < kPasses; ++index)
		{
			const bool full = index == 0 || index == kPasses - 1;
			const bool tiles = !full;
			glBindTexture(GL_TEXTURE_2D, textures_[index]);
			glTexImage2D(GL_TEXTURE_2D, 0, tiles ? GL_RG16F : GL_RGBA16F, tiles ? tileWidth : width,
				index == 2 || index == 3 ? tileHeight : height, 0, tiles ? GL_RG : GL_RGBA, GL_HALF_FLOAT, nullptr);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, index == kPasses - 1 ? GL_LINEAR : GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, index == kPasses - 1 ? GL_LINEAR : GL_NEAREST);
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
			Log::getInstance()->output(LOG_ERROR, "OpenGL motion blur targets %dx%d allocation failed", width, height);
			ReleaseTargets();
			return false;
		}
		width_ = width;
		height_ = height;
		tileSize_ = tileSize;
		tileWidth_ = tileWidth;
		tileHeight_ = tileHeight;
		return true;
	}

	GLuint OpenGLMotionBlur::Apply(OpenGLRenderBackend *, OpenGLRenderBackend *context, GLuint color, GLuint motion,
		GLuint depth, int width, int height, int tileSize, MotionBlurShaderConstants constants)
	{
		if(!Ready() || !color || !motion || !depth || tileSize <= 0 || !ResizeTargets(width, height, tileSize))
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
		const GLuint inputs[3] = {color, motion, depth};
		for(unsigned int unit = 0; unit < 3; ++unit)
		{
			glActiveTexture(GL_TEXTURE0 + unit);
			glBindTexture(GL_TEXTURE_2D, inputs[unit]);
			glBindSampler(unit, 0);
		}
		for(unsigned int pass = 0; pass < kPasses; ++pass)
		{
			constants.blurParameters[3] = static_cast<float>(pass);
			glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
			glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(constants), &constants);
			glBindBuffer(GL_UNIFORM_BUFFER, 0);
			glActiveTexture(GL_TEXTURE3);
			glBindTexture(GL_TEXTURE_2D, pass >= 2 ? textures_[pass - 1] : 0);
			glBindSampler(3, 0);
			glActiveTexture(GL_TEXTURE4);
			glBindTexture(GL_TEXTURE_2D, pass >= 1 ? textures_[0] : 0);
			glBindSampler(4, 0);
			glBindFramebuffer(GL_FRAMEBUFFER, framebuffers_[pass]);
			const bool full = pass == 0 || pass == kPasses - 1;
			glViewport(0, 0, full ? width_ : tileWidth_, pass == 2 || pass == 3 ? tileHeight_ : height_);
			glDrawArrays(GL_TRIANGLES, 0, 3);
		}
		for(unsigned int unit = 0; unit < 5; ++unit)
		{
			glActiveTexture(GL_TEXTURE0 + unit);
			glBindTexture(GL_TEXTURE_2D, 0);
		}
		glActiveTexture(GL_TEXTURE0);
		glUseProgram(0);
		return textures_[kPasses - 1];
	}
}
}
