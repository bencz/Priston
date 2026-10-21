#include "render/backends/opengl/OpenGLDepthOfField.h"
#include "render/CompiledShaders.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLShaders.h"

#include "core/diagnostics/Log.h"

namespace Priston
{
namespace Render
{
	OpenGLDepthOfField::~OpenGLDepthOfField()
	{
		Shutdown();
	}

	bool OpenGLDepthOfField::Initialize(OpenGLRenderBackend *)
	{
		Shutdown();
		program_ = LinkOpenGLProgram(CompiledShaders::FullscreenVertex, CompiledShaders::DepthOfFieldFragment,
			"depth of field");
		glGenBuffers(1, &constantBuffer_);
		if(!program_ || !constantBuffer_ || !CheckOpenGLUniformBlock(program_, "depth of field",
			"DepthOfFieldConstants", static_cast<GLint>(sizeof(DepthOfFieldShaderConstants))))
		{
			Shutdown();
			return false;
		}
		glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, sizeof(DepthOfFieldShaderConstants), nullptr, GL_STREAM_DRAW);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		return true;
	}

	void OpenGLDepthOfField::Shutdown()
	{
		ReleaseTargets();
		if(program_) glDeleteProgram(program_);
		if(constantBuffer_) glDeleteBuffers(1, &constantBuffer_);
		program_ = constantBuffer_ = 0;
	}

	std::uint64_t OpenGLDepthOfField::TargetTexels() const
	{
		std::uint64_t texels = 0;
		for(const auto &size : sizes_)
			texels += std::uint64_t(size[0]) * std::uint64_t(size[1]);
		return texels;
	}

	void OpenGLDepthOfField::ReleaseTargets()
	{
		if(framebuffers_[0]) glDeleteFramebuffers(kTargets, framebuffers_);
		if(textures_[0]) glDeleteTextures(kTargets, textures_);
		for(unsigned int index = 0; index < kTargets; ++index)
		{
			framebuffers_[index] = textures_[index] = 0;
			sizes_[index][0] = sizes_[index][1] = 0;
		}
		width_ = height_ = tileSize_ = 0;
	}

	bool OpenGLDepthOfField::ResizeTargets(int width, int height, int tileSize)
	{
		if(width == width_ && height == height_ && tileSize == tileSize_ && framebuffers_[kTargets - 1])
			return true;
		ReleaseTargets();
		const int halfWidth = (width + 1) / 2, halfHeight = (height + 1) / 2;
		const int tileWidth = (halfWidth + tileSize - 1) / tileSize, tileHeight = (halfHeight + tileSize - 1) / tileSize;
		const int sizes[kTargets][2] = {{halfWidth, halfHeight}, {tileWidth, tileHeight}, {tileWidth, tileHeight},
			{halfWidth, halfHeight}, {halfWidth, halfHeight}, {width, height}};
		GLint activeTexture = 0, textureBinding = 0;
		glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
		glActiveTexture(GL_TEXTURE0);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &textureBinding);
		glGenTextures(kTargets, textures_);
		glGenFramebuffers(kTargets, framebuffers_);
		bool complete = true;
		for(unsigned int index = 0; complete && index < kTargets; ++index)
		{
			const bool tiles = index == 1 || index == 2;
			glBindTexture(GL_TEXTURE_2D, textures_[index]);
			glTexImage2D(GL_TEXTURE_2D, 0, tiles ? GL_RG16F : GL_RGBA16F, sizes[index][0], sizes[index][1], 0,
				tiles ? GL_RG : GL_RGBA, GL_HALF_FLOAT, nullptr);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, tiles ? GL_NEAREST : GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, tiles ? GL_NEAREST : GL_LINEAR);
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
			Log::getInstance()->output(LOG_ERROR, "OpenGL depth of field targets %dx%d allocation failed", width, height);
			ReleaseTargets();
			return false;
		}
		width_ = width;
		height_ = height;
		tileSize_ = tileSize;
		for(unsigned int index = 0; index < kTargets; ++index)
		{
			sizes_[index][0] = sizes[index][0];
			sizes_[index][1] = sizes[index][1];
		}
		return true;
	}

	GLuint OpenGLDepthOfField::Apply(OpenGLRenderBackend *, OpenGLRenderBackend *context, GLuint color, GLuint depth,
		int width, int height, int tileSize, DepthOfFieldShaderConstants constants)
	{
		if(!Ready() || !color || !depth || tileSize <= 0 || !ResizeTargets(width, height, tileSize))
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
		// Pass n writes target n: half copy, tile maxima, neighbourhood maxima,
		// background, foreground, result.
		for(unsigned int pass = 0; pass < kTargets; ++pass)
		{
			constants.passParameters[2] = static_cast<float>(pass);
			glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
			glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(constants), &constants);
			glBindBuffer(GL_UNIFORM_BUFFER, 0);
			// Inputs by binding: color, depth, half copy, tiles, background, foreground.
			const GLuint inputs[6] = {color, depth, pass == 0 ? 0u : textures_[0],
				pass == 2 ? textures_[1] : pass == 4 ? textures_[2] : 0u,
				pass == 5 ? textures_[3] : 0u, pass == 5 ? textures_[4] : 0u};
			for(unsigned int unit = 0; unit < 6; ++unit)
			{
				glActiveTexture(GL_TEXTURE0 + unit);
				glBindTexture(GL_TEXTURE_2D, inputs[unit]);
				glBindSampler(unit, 0);
			}
			glBindFramebuffer(GL_FRAMEBUFFER, framebuffers_[pass]);
			glViewport(0, 0, sizes_[pass][0], sizes_[pass][1]);
			glDrawArrays(GL_TRIANGLES, 0, 3);
		}
		for(unsigned int unit = 0; unit < 6; ++unit)
		{
			glActiveTexture(GL_TEXTURE0 + unit);
			glBindTexture(GL_TEXTURE_2D, 0);
		}
		glActiveTexture(GL_TEXTURE0);
		glUseProgram(0);
		return textures_[kTargets - 1];
	}
}
}
