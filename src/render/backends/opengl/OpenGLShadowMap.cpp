#include "render/backends/opengl/OpenGLShadowMap.h"

#include <algorithm>

#include "core/diagnostics/Log.h"

namespace Priston
{
namespace Render
{
	OpenGLShadowMap::~OpenGLShadowMap()
	{
		Shutdown();
	}

	bool OpenGLShadowMap::Initialize(const std::array<int, kDirectionalShadowCascadeCount> &resolutions)
	{
		Shutdown();
		GLint drawFramebuffer = 0, readFramebuffer = 0, activeTexture = 0, textureBinding = 0;
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFramebuffer);
		glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFramebuffer);
		glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
		glActiveTexture(GL_TEXTURE0);
		const GLenum target = GL_TEXTURE_2D;
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &textureBinding);
		const auto restoreBindings = [&]
		{
			glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFramebuffer));
			glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(readFramebuffer));
			glBindTexture(target, static_cast<GLuint>(textureBinding));
			glActiveTexture(static_cast<GLenum>(activeTexture));
		};
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
		{
			resolutions_[cascade] = std::max(256, resolutions[cascade]);
			glGenTextures(1, &depthTextures_[cascade]);
			glBindTexture(target, depthTextures_[cascade]);
			glTexImage2D(target, 0, GL_DEPTH_COMPONENT24, resolutions_[cascade], resolutions_[cascade],
				0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
			glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glTexParameteri(target, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_R_TO_TEXTURE);
			glTexParameteri(target, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
			glGenFramebuffers(1, &framebuffers_[cascade]);
			glBindFramebuffer(GL_FRAMEBUFFER, framebuffers_[cascade]);
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
				GL_TEXTURE_2D, depthTextures_[cascade], 0);
			glDrawBuffer(GL_NONE);
			glReadBuffer(GL_NONE);
			if(glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
			{
				Log::getInstance()->output(LOG_ERROR, "OpenGL shadow target %u is incomplete", cascade);
				Shutdown();
				restoreBindings();
				return false;
			}
		}
		restoreBindings();
		ready_ = glGetError() == GL_NO_ERROR;
		if(!ready_)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL directional shadow target allocation failed");
			Shutdown();
			return false;
		}
		Log::getInstance()->output(LOG_DEBUG, "OpenGL shadow targets: sizes=%d/%d/%d",
			resolutions_[0], resolutions_[1], resolutions_[2]);
		return true;
	}

	void OpenGLShadowMap::Shutdown()
	{
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
		{
			// Shutdown is also reached by the process-global RenderDevice destructor.
			// Avoid calling through a GL loader after the window/context owner has
			// already performed an explicit shutdown and cleared these handles.
			if(depthTextures_[cascade])
				glDeleteTextures(1, &depthTextures_[cascade]);
			depthTextures_[cascade] = 0;
		}
		for(auto& framebuffer : framebuffers_)
		{
			if(framebuffer) glDeleteFramebuffers(1, &framebuffer);
			framebuffer = 0;
		}
		ready_ = false;
		resolutions_ = {};
		passActive_ = false;
	}

	void OpenGLShadowMap::BeginCascade(unsigned int cascade)
	{
		if(!ready_ || cascade >= kDirectionalShadowCascadeCount)
			return;
		if(!passActive_)
		{
			passActive_ = true;
			glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &savedDrawFramebuffer_);
			glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &savedReadFramebuffer_);
			glGetIntegerv(GL_DRAW_BUFFER, &savedDrawBuffer_);
			glGetIntegerv(GL_READ_BUFFER, &savedReadBuffer_);
			glGetIntegerv(GL_VIEWPORT, savedViewport_);
			glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &savedVertexArray_);
			savedScissorEnabled_ = glIsEnabled(GL_SCISSOR_TEST);
			glGetIntegerv(GL_SCISSOR_BOX, savedScissorBox_);
		}
		for(unsigned int index = 0; index < kDirectionalShadowCascadeCount + 1; ++index)
		{
			glActiveTexture(GL_TEXTURE0 + 8 + index);
			glBindTexture(GL_TEXTURE_2D, 0);
			glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
		}
		glActiveTexture(GL_TEXTURE0);
		glBindFramebuffer(GL_FRAMEBUFFER, framebuffers_[cascade]);
		glDrawBuffer(GL_NONE);
		glReadBuffer(GL_NONE);
		glViewport(0, 0, resolutions_[cascade], resolutions_[cascade]);
		// Scene/portrait scissor rectangles must not clip cascade clears or casters.
		glDisable(GL_SCISSOR_TEST);
		glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
		glDepthMask(GL_TRUE);
		glClearDepth(1.0);
		glClear(GL_DEPTH_BUFFER_BIT);
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glDisable(GL_BLEND);
	}

	void OpenGLShadowMap::EndCascades()
	{
		if(!ready_ || !passActive_)
			return;
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(savedDrawFramebuffer_));
		glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(savedReadFramebuffer_));
		glDrawBuffer(static_cast<GLenum>(savedDrawBuffer_));
		glReadBuffer(static_cast<GLenum>(savedReadBuffer_));
		glViewport(savedViewport_[0], savedViewport_[1], savedViewport_[2], savedViewport_[3]);
		glBindVertexArray(static_cast<GLuint>(savedVertexArray_));
		glScissor(savedScissorBox_[0], savedScissorBox_[1], savedScissorBox_[2], savedScissorBox_[3]);
		if(savedScissorEnabled_)
			glEnable(GL_SCISSOR_TEST);
		else
			glDisable(GL_SCISSOR_TEST);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glDepthMask(GL_TRUE);
		glEnable(GL_DEPTH_TEST);
		passActive_ = false;
	}

	bool OpenGLShadowMap::ReadDepth(OpenGLRenderBackend *, unsigned int cascade, std::vector<float> &depth,
		int &size) const
	{
		if(!ready_ || cascade >= kDirectionalShadowCascadeCount || !depthTextures_[cascade])
			return false;
		GLint activeTexture = 0, binding = 0;
		glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
		glActiveTexture(GL_TEXTURE0);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &binding);
		glBindTexture(GL_TEXTURE_2D, depthTextures_[cascade]);
		size = resolutions_[cascade];
		depth.resize(static_cast<std::size_t>(size) * size);
		glPixelStorei(GL_PACK_ALIGNMENT, 4);
		glGetTexImage(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, GL_FLOAT, depth.data());
		glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(binding));
		glActiveTexture(static_cast<GLenum>(activeTexture));
		return glGetError() == GL_NO_ERROR;
	}
}
}
