#include "render/backends/opengl/OpenGLAmbientOcclusion.h"
#include "render/CompiledShaders.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLShaders.h"

#include "core/diagnostics/Log.h"

namespace Priston
{
namespace Render
{
	OpenGLAmbientOcclusion::~OpenGLAmbientOcclusion()
	{
		Shutdown();
	}

	bool OpenGLAmbientOcclusion::Initialize(OpenGLRenderBackend *)
	{
		Shutdown();
		occlusionProgram_ = LinkOpenGLProgram(CompiledShaders::FullscreenVertex,
			CompiledShaders::AmbientOcclusionFragment, "ambient occlusion");
		filterProgram_ = LinkOpenGLProgram(CompiledShaders::FullscreenVertex,
			CompiledShaders::AmbientOcclusionFilterFragment, "ambient occlusion filter");
		glGenBuffers(1, &constantBuffer_);
		const GLint bytes = static_cast<GLint>(sizeof(AmbientOcclusionShaderConstants));
		if(!occlusionProgram_ || !filterProgram_ || !constantBuffer_ ||
			!CheckOpenGLUniformBlock(occlusionProgram_, "ambient occlusion", "AmbientOcclusionConstants", bytes) ||
			!CheckOpenGLUniformBlock(filterProgram_, "ambient occlusion filter", "AmbientOcclusionConstants", bytes))
		{
			Shutdown();
			return false;
		}
		glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, bytes, nullptr, GL_STREAM_DRAW);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		return true;
	}

	void OpenGLAmbientOcclusion::Shutdown()
	{
		ReleaseTargets();
		if(occlusionProgram_) glDeleteProgram(occlusionProgram_);
		if(filterProgram_) glDeleteProgram(filterProgram_);
		if(constantBuffer_) glDeleteBuffers(1, &constantBuffer_);
		occlusionProgram_ = filterProgram_ = constantBuffer_ = 0;
	}

	void OpenGLAmbientOcclusion::ReleaseTargets()
	{
		for(unsigned int index = 0; index < 2; ++index)
		{
			if(occlusionFramebuffers_[index]) glDeleteFramebuffers(1, &occlusionFramebuffers_[index]);
			if(occlusionTextures_[index]) glDeleteTextures(1, &occlusionTextures_[index]);
			occlusionFramebuffers_[index] = occlusionTextures_[index] = 0;
		}
		halfWidth_ = halfHeight_ = 0;
	}

	bool OpenGLAmbientOcclusion::ResizeTargets(int width, int height)
	{
		const int halfWidth = (width + 1) / 2, halfHeight = (height + 1) / 2;
		if(halfWidth == halfWidth_ && halfHeight == halfHeight_ && occlusionFramebuffers_[1])
			return true;
		ReleaseTargets();
		GLint activeTexture = 0, textureBinding = 0;
		glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
		glActiveTexture(GL_TEXTURE0);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &textureBinding);
		glGenTextures(2, occlusionTextures_);
		glGenFramebuffers(2, occlusionFramebuffers_);
		bool complete = true;
		for(unsigned int index = 0; complete && index < 2; ++index)
		{
			glBindTexture(GL_TEXTURE_2D, occlusionTextures_[index]);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, halfWidth, halfHeight, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glBindFramebuffer(GL_FRAMEBUFFER, occlusionFramebuffers_[index]);
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, occlusionTextures_[index], 0);
			complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
		}
		glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(textureBinding));
		glActiveTexture(static_cast<GLenum>(activeTexture));
		if(!complete || glGetError() != GL_NO_ERROR)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL ambient occlusion targets %dx%d allocation failed",
				halfWidth, halfHeight);
			ReleaseTargets();
			return false;
		}
		halfWidth_ = halfWidth;
		halfHeight_ = halfHeight;
		return true;
	}

	void OpenGLAmbientOcclusion::DrawPass(GLuint program, GLuint framebuffer, GLuint source)
	{
		glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
		glUseProgram(program);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, source);
		glBindSampler(0, 0);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}

	bool OpenGLAmbientOcclusion::Resolve(OpenGLRenderBackend *, OpenGLRenderBackend *context, GLuint depth,
		int width, int height, const AmbientOcclusionShaderConstants &constants)
	{
		if(!Ready() || !depth)
			return false;
		GLint savedDraw = 0, savedRead = 0, savedViewport[4] = {}, savedVertexArray = 0;
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &savedDraw);
		glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &savedRead);
		glGetIntegerv(GL_VIEWPORT, savedViewport);
		glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &savedVertexArray);
		const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
		if(!ResizeTargets(width, height))
			return false;
		glActiveTexture(GL_TEXTURE0 + 16);
		glBindTexture(GL_TEXTURE_2D, 0);
		glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
		glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(constants), &constants);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		glBindBufferBase(GL_UNIFORM_BUFFER, 0, constantBuffer_);
		glBindVertexArray(context ? context->DefaultVertexArray() : 0);
		glDisable(GL_SCISSOR_TEST);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
		glDisable(GL_BLEND);
		glDisable(GL_CULL_FACE);
		glViewport(0, 0, halfWidth_, halfHeight_);
		DrawPass(occlusionProgram_, occlusionFramebuffers_[0], depth);
		DrawPass(filterProgram_, occlusionFramebuffers_[1], occlusionTextures_[0]);
		glBindTexture(GL_TEXTURE_2D, 0);
		glUseProgram(0);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(savedDraw));
		glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(savedRead));
		glViewport(savedViewport[0], savedViewport[1], savedViewport[2], savedViewport[3]);
		glBindVertexArray(static_cast<GLuint>(savedVertexArray));
		if(scissor)
			glEnable(GL_SCISSOR_TEST);
		glDepthMask(GL_TRUE);
		glEnable(GL_DEPTH_TEST);
		return true;
	}
}
}
