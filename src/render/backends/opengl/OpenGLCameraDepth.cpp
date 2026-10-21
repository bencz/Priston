#include "render/backends/opengl/OpenGLCameraDepth.h"

#include "core/diagnostics/Log.h"

namespace Priston
{
namespace Render
{
	OpenGLCameraDepth::~OpenGLCameraDepth()
	{
		Shutdown();
	}

	void OpenGLCameraDepth::Shutdown()
	{
		ReleaseTargets();
		passActive_ = false;
	}

	void OpenGLCameraDepth::ReleaseTargets()
	{
		const GLuint framebuffers[2] = {depthFramebuffer_, motionFramebuffer_};
		const GLuint textures[2] = {depthTexture_, motionTexture_};
		if(depthFramebuffer_ || motionFramebuffer_) glDeleteFramebuffers(2, framebuffers);
		if(depthTexture_ || motionTexture_) glDeleteTextures(2, textures);
		depthFramebuffer_ = motionFramebuffer_ = depthTexture_ = motionTexture_ = 0;
		width_ = height_ = 0;
	}

	bool OpenGLCameraDepth::ResizeTargets(int width, int height, bool motion)
	{
		if(width == width_ && height == height_ && depthFramebuffer_ && (!motion || motionFramebuffer_))
			return true;
		ReleaseTargets();
		GLint activeTexture = 0, textureBinding = 0;
		glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
		glActiveTexture(GL_TEXTURE0);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &textureBinding);
		const auto allocate = [](GLuint texture, GLint format, GLenum layout, GLenum type, int w, int h)
		{
			glBindTexture(GL_TEXTURE_2D, texture);
			glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, layout, type, nullptr);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		};
		glGenTextures(1, &depthTexture_);
		allocate(depthTexture_, GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT, width, height);
		// Depth only, and depth with motion: the same depth texture in both.
		glGenFramebuffers(1, &depthFramebuffer_);
		glBindFramebuffer(GL_FRAMEBUFFER, depthFramebuffer_);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTexture_, 0);
		glDrawBuffer(GL_NONE);
		glReadBuffer(GL_NONE);
		bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
		if(complete && motion)
		{
			glGenTextures(1, &motionTexture_);
			allocate(motionTexture_, GL_RG16F, GL_RG, GL_HALF_FLOAT, width, height);
			glGenFramebuffers(1, &motionFramebuffer_);
			glBindFramebuffer(GL_FRAMEBUFFER, motionFramebuffer_);
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTexture_, 0);
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, motionTexture_, 0);
			glDrawBuffer(GL_COLOR_ATTACHMENT0);
			complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
		}
		glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(textureBinding));
		glActiveTexture(static_cast<GLenum>(activeTexture));
		if(!complete || glGetError() != GL_NO_ERROR)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL camera depth %dx%d allocation failed", width, height);
			ReleaseTargets();
			return false;
		}
		width_ = width;
		height_ = height;
		return true;
	}

	bool OpenGLCameraDepth::Begin(OpenGLRenderBackend *, OpenGLRenderBackend *, int width, int height, bool motion)
	{
		if(width <= 0 || height <= 0 || passActive_)
			return false;
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &savedDrawFramebuffer_);
		glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &savedReadFramebuffer_);
		glGetIntegerv(GL_VIEWPORT, savedViewport_);
		savedScissorEnabled_ = glIsEnabled(GL_SCISSOR_TEST);
		if(!ResizeTargets(width, height, motion))
		{
			glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(savedDrawFramebuffer_));
			glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(savedReadFramebuffer_));
			return false;
		}
		passActive_ = true;
		// The occlusion, temporal and reflection passes read these targets on units
		// 0-3 and 16-18.
		const GLenum units[] = {0u, 1u, 2u, 3u, 16u, 17u, 18u};
		for(const GLenum unit : units)
		{
			glActiveTexture(GL_TEXTURE0 + unit);
			glBindTexture(GL_TEXTURE_2D, 0);
		}
		glActiveTexture(GL_TEXTURE0);
		glBindFramebuffer(GL_FRAMEBUFFER, motion ? motionFramebuffer_ : depthFramebuffer_);
		glViewport(0, 0, width, height);
		glDisable(GL_SCISSOR_TEST);
		glColorMask(motion, motion, motion, motion);
		glDepthMask(GL_TRUE);
		glClearDepth(1.0);
		GLfloat clearColor[4] = {};
		glGetFloatv(GL_COLOR_CLEAR_VALUE, clearColor);
		glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
		glClear(GL_DEPTH_BUFFER_BIT | (motion ? GL_COLOR_BUFFER_BIT : 0));
		glClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glDisable(GL_BLEND);
		return true;
	}

	void OpenGLCameraDepth::End(OpenGLRenderBackend *)
	{
		if(!passActive_)
			return;
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(savedDrawFramebuffer_));
		glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(savedReadFramebuffer_));
		glViewport(savedViewport_[0], savedViewport_[1], savedViewport_[2], savedViewport_[3]);
		if(savedScissorEnabled_)
			glEnable(GL_SCISSOR_TEST);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glDepthMask(GL_TRUE);
		glEnable(GL_DEPTH_TEST);
		passActive_ = false;
	}
}
}
