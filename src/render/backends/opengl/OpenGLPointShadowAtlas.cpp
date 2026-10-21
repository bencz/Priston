#include "render/backends/opengl/OpenGLPointShadowAtlas.h"
#include "render/CompiledShaders.h"
#include "render/backends/opengl/OpenGLShaders.h"
#include "render/shared/PassConstants.h"

#include <algorithm>

#include "core/diagnostics/Log.h"

namespace Priston
{
namespace Render
{
	namespace
	{
		constexpr GLint kRestoreDepthUnit = 12;
		constexpr GLuint kRestoreConstantsBinding = 3;
	}

	OpenGLPointShadowAtlas::~OpenGLPointShadowAtlas()
	{
		Shutdown();
	}

	bool OpenGLPointShadowAtlas::CreateRestoreProgram()
	{
		restoreProgram_ = LinkOpenGLProgram(CompiledShaders::PointShadowRestoreVertex,
			CompiledShaders::PointShadowRestoreFragment, "point shadow restore");
		if(!restoreProgram_ || !CheckOpenGLUniformBlock(restoreProgram_, "point shadow restore", "RestoreConstants",
			sizeof(PointShadowRestoreConstants)))
			return false;
		glGenBuffers(1, &restoreConstants_);
		if(!restoreConstants_)
			return false;
		glBindBuffer(GL_UNIFORM_BUFFER, restoreConstants_);
		glBufferData(GL_UNIFORM_BUFFER, sizeof(PointShadowRestoreConstants), nullptr, GL_STREAM_DRAW);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		glGenVertexArrays(1, &restoreVertexArray_);
		return restoreVertexArray_ != 0;
	}

	bool OpenGLPointShadowAtlas::Initialize(OpenGLRenderBackend *, int resolution)
	{
		Shutdown();
		GLint drawFramebuffer = 0, readFramebuffer = 0, activeTexture = 0, textureBinding = 0;
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFramebuffer);
		glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFramebuffer);
		glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
		glActiveTexture(GL_TEXTURE0);
		glGetIntegerv(GL_TEXTURE_BINDING_2D_ARRAY, &textureBinding);
		resolution_ = std::max(64, resolution);
		bool complete = CreateRestoreProgram();
		for(unsigned int layer = 0; complete && layer < LayerCount; ++layer)
		{
			glGenTextures(1, &textures_[layer]);
			glBindTexture(GL_TEXTURE_2D_ARRAY, textures_[layer]);
			glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT24, resolution_, resolution_,
				kSliceCount, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
			glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_MODE, GL_NONE);
			glGenFramebuffers(kSliceCount, framebuffers_[layer]);
			for(unsigned int slice = 0; complete && slice < kSliceCount; ++slice)
			{
				glBindFramebuffer(GL_FRAMEBUFFER, framebuffers_[layer][slice]);
				glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, textures_[layer], 0, slice);
				glDrawBuffer(GL_NONE);
				glReadBuffer(GL_NONE);
				complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
			}
		}
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFramebuffer));
		glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(readFramebuffer));
		glBindTexture(GL_TEXTURE_2D_ARRAY, static_cast<GLuint>(textureBinding));
		glActiveTexture(static_cast<GLenum>(activeTexture));
		if(!complete || glGetError() != GL_NO_ERROR)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL point shadow atlas allocation failed");
			Shutdown();
			return false;
		}
		ready_ = true;
		Log::getInstance()->output(LOG_DEBUG, "OpenGL point shadow atlas: face=%d layers=%u",
			resolution_, kSliceCount);
		return true;
	}

	void OpenGLPointShadowAtlas::Shutdown()
	{
		// Also reached by the process-global RenderDevice destructor after an
		// explicit shutdown; cleared handles never call through the GL loader.
		for(auto &layer : framebuffers_)
			if(layer[0])
			{
				glDeleteFramebuffers(kSliceCount, layer);
				std::fill(std::begin(layer), std::end(layer), 0u);
			}
		for(auto &texture : textures_)
		{
			if(texture) glDeleteTextures(1, &texture);
			texture = 0;
		}
		if(restoreProgram_) glDeleteProgram(restoreProgram_);
		if(restoreVertexArray_) glDeleteVertexArrays(1, &restoreVertexArray_);
		if(restoreConstants_) glDeleteBuffers(1, &restoreConstants_);
		restoreProgram_ = restoreVertexArray_ = restoreConstants_ = 0;
		ready_ = false;
		resolution_ = 0;
		passActive_ = false;
	}

	void OpenGLPointShadowAtlas::BeginPass(OpenGLRenderBackend *)
	{
		if(!ready_ || passActive_)
			return;
		passActive_ = true;
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &savedDrawFramebuffer_);
		glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &savedReadFramebuffer_);
		glGetIntegerv(GL_DRAW_BUFFER, &savedDrawBuffer_);
		glGetIntegerv(GL_READ_BUFFER, &savedReadBuffer_);
		glGetIntegerv(GL_VIEWPORT, savedViewport_);
		glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &savedVertexArray_);
		savedScissorEnabled_ = glIsEnabled(GL_SCISSOR_TEST);
		glGetIntegerv(GL_SCISSOR_BOX, savedScissorBox_);
		for(unsigned int index = 0; index < kDirectionalShadowCascadeCount + 1; ++index)
		{
			glActiveTexture(GL_TEXTURE0 + 8 + index);
			glBindTexture(GL_TEXTURE_2D, 0);
			glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
		}
		glActiveTexture(GL_TEXTURE0);
		glViewport(0, 0, resolution_, resolution_);
		// Scene/portrait scissor rectangles must not clip clears, copies or casters.
		glDisable(GL_SCISSOR_TEST);
		glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
		glDepthMask(GL_TRUE);
		glClearDepth(1.0);
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glDisable(GL_BLEND);
	}

	void OpenGLPointShadowAtlas::BeginStaticFace(OpenGLRenderBackend *, unsigned int slot, unsigned int face)
	{
		if(!passActive_ || slot >= kPointShadowLightCount || face >= kPointShadowFaceCount)
			return;
		glBindFramebuffer(GL_FRAMEBUFFER, framebuffers_[Static][PointShadowFaceSlice(slot, face)]);
		glClear(GL_DEPTH_BUFFER_BIT);
	}

	void OpenGLPointShadowAtlas::CopyStaticFace(OpenGLRenderBackend *, unsigned int slot, unsigned int face)
	{
		if(!passActive_ || slot >= kPointShadowLightCount || face >= kPointShadowFaceCount)
			return;
		const unsigned int slice = PointShadowFaceSlice(slot, face);
		glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffers_[Static][slice]);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffers_[Composed][slice]);
		glBlitFramebuffer(0, 0, resolution_, resolution_, 0, 0, resolution_, resolution_,
			GL_DEPTH_BUFFER_BIT, GL_NEAREST);
	}

	void OpenGLPointShadowAtlas::RestoreStaticRect(OpenGLRenderBackend *, unsigned int slot, unsigned int face,
		const PointShadowRect &rect)
	{
		if(!passActive_ || slot >= kPointShadowLightCount || face >= kPointShadowFaceCount || rect.Empty())
			return;
		const unsigned int slice = PointShadowFaceSlice(slot, face);
		glBindFramebuffer(GL_FRAMEBUFFER, framebuffers_[Composed][slice]);
		glUseProgram(restoreProgram_);
		const PointShadowRestoreConstants constants = {{rect.minimum[0], rect.minimum[1], rect.maximum[0], rect.maximum[1]},
			{slice, 0, 0, 0}};
		glBindBuffer(GL_UNIFORM_BUFFER, restoreConstants_);
		glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(constants), &constants);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		glBindBufferBase(GL_UNIFORM_BUFFER, kRestoreConstantsBinding, restoreConstants_);
		glActiveTexture(GL_TEXTURE0 + kRestoreDepthUnit);
		glBindTexture(GL_TEXTURE_2D_ARRAY, textures_[Static]);
		glBindVertexArray(restoreVertexArray_);
		glDisable(GL_CULL_FACE);
		glDepthFunc(GL_ALWAYS);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		glDepthFunc(GL_LEQUAL);
		glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
		glActiveTexture(GL_TEXTURE0);
		glBindVertexArray(0);
		glUseProgram(0);
	}

	void OpenGLPointShadowAtlas::BindComposedFace(OpenGLRenderBackend *, unsigned int slot, unsigned int face)
	{
		if(!passActive_ || slot >= kPointShadowLightCount || face >= kPointShadowFaceCount)
			return;
		glBindFramebuffer(GL_FRAMEBUFFER, framebuffers_[Composed][PointShadowFaceSlice(slot, face)]);
	}

	void OpenGLPointShadowAtlas::EndPass(OpenGLRenderBackend *)
	{
		if(!passActive_)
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
}
}
