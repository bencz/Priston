#include "Render/opengl/OpenGLFilterEffect.h"

#include <algorithm>

#include "Log/Log.h"

namespace Priston
{
namespace Render
{
	namespace
	{
		bool ShaderCompiled(GLuint shader, const char *label)
		{
			GLint compiled = GL_FALSE;
			glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
			if(compiled == GL_TRUE)
				return true;

			char log[4096] = {};
			glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL filter %s shader compile failed: %s", label, log);
			return false;
		}

		bool ProgramLinked(GLuint program)
		{
			GLint linked = GL_FALSE;
			glGetProgramiv(program, GL_LINK_STATUS, &linked);
			if(linked == GL_TRUE)
				return true;

			char log[4096] = {};
			glGetProgramInfoLog(program, sizeof(log), nullptr, log);
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL filter shader link failed: %s", log);
			return false;
		}

		void AllocateTexture(GLuint texture, int width, int height)
		{
			glBindTexture(GL_TEXTURE_2D, texture);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0,
				GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		}

		bool AttachTarget(GLuint framebuffer, GLuint texture, const char *label)
		{
			glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
				GL_TEXTURE_2D, texture, 0);
			if(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
				return true;
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL filter %s framebuffer is incomplete", label);
			return false;
		}
	}

	bool OpenGLFilterEffect::Initialize(OpenGLRenderBackend *)
	{
		Shutdown();
		const char *vertex = R"GLSL(#version 330 core
out vec2 uv;
void main()
{
    vec2 position = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    gl_Position = vec4(position, 0.0, 1.0);
    uv = position * 0.5 + 0.5;
}
)GLSL";
		const char *fragment = R"GLSL(#version 330 core
out vec4 fragmentColor;
uniform sampler2D primaryTexture;
uniform sampler2D secondaryTexture;
uniform vec4 controls;
uniform int passMode;
in vec2 uv;

vec4 alphaComposite(vec4 destination, vec4 source, float vertexAlpha)
{
    vec4 modulated = vec4(source.rgb, source.a * vertexAlpha);
    return modulated * modulated.a + destination * (1.0 - modulated.a);
}

void main()
{
    vec4 primary = texture(primaryTexture, uv);
    if(passMode == 1)
    {
        fragmentColor = alphaComposite(texture(secondaryTexture, uv),
            primary, controls.x);
        return;
    }
    if(passMode == 2)
    {
        vec2 texel = controls.zw;
        const float quarterAlpha = 63.0 / 255.0;
        vec4 sampleColor = texture(secondaryTexture, uv + vec2(texel.x, 0.0));
        vec4 blurred = vec4(sampleColor.rgb, sampleColor.a * quarterAlpha);
        blurred = alphaComposite(blurred,
            texture(secondaryTexture, uv + vec2(0.0, texel.y)), quarterAlpha);
        blurred = alphaComposite(blurred,
            texture(secondaryTexture, uv - vec2(texel.x, 0.0)), quarterAlpha);
        blurred = alphaComposite(blurred,
            texture(secondaryTexture, uv - vec2(0.0, texel.y)), quarterAlpha);
        fragmentColor = alphaComposite(blurred, primary, controls.y);
        return;
    }
    fragmentColor = primary;
}
)GLSL";

		program_ = glCreateProgram();
		if(!program_)
			return false;
		const char *sources[2] = {vertex, fragment};
		const GLenum types[2] = {GL_VERTEX_SHADER, GL_FRAGMENT_SHADER};
		const char *labels[2] = {"vertex", "fragment"};
		for(int index = 0; index < 2; ++index)
		{
			const GLuint shader = glCreateShader(types[index]);
			if(!shader)
			{
				Shutdown();
				return false;
			}
			glShaderSource(shader, 1, &sources[index], nullptr);
			glCompileShader(shader);
			if(!ShaderCompiled(shader, labels[index]))
			{
				glDeleteShader(shader);
				Shutdown();
				return false;
			}
			glAttachShader(program_, shader);
			glDeleteShader(shader);
		}
		glLinkProgram(program_);
		if(!ProgramLinked(program_))
		{
			Shutdown();
			return false;
		}

		controls_ = glGetUniformLocation(program_, "controls");
		primarySampler_ = glGetUniformLocation(program_, "primaryTexture");
		secondarySampler_ = glGetUniformLocation(program_, "secondaryTexture");
		modeUniform_ = glGetUniformLocation(program_, "passMode");
		if(controls_ < 0 || primarySampler_ < 0 || secondarySampler_ < 0 || modeUniform_ < 0)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL filter shader interface is incomplete");
			Shutdown();
			return false;
		}
		return true;
	}

	void OpenGLFilterEffect::Shutdown()
	{
		ReleaseTargets();
		if(program_)
			glDeleteProgram(program_);
		program_ = 0;
		controls_ = -1;
		primarySampler_ = -1;
		secondarySampler_ = -1;
		modeUniform_ = -1;
	}

	void OpenGLFilterEffect::ReleaseTargets()
	{
		if(quarterFramebuffer_)
			glDeleteFramebuffers(1, &quarterFramebuffer_);
		if(quarterTexture_)
			glDeleteTextures(1, &quarterTexture_);
		glDeleteFramebuffers(2, historyFramebuffers_);
		glDeleteTextures(2, historyTextures_);
		if(sceneFramebuffer_)
			glDeleteFramebuffers(1, &sceneFramebuffer_);
		if(sceneTexture_)
			glDeleteTextures(1, &sceneTexture_);
		sceneTexture_ = 0;
		sceneFramebuffer_ = 0;
		historyTextures_[0] = historyTextures_[1] = 0;
		historyFramebuffers_[0] = historyFramebuffers_[1] = 0;
		quarterTexture_ = 0;
		quarterFramebuffer_ = 0;
		width_ = height_ = quarterWidth_ = quarterHeight_ = 0;
		historyRead_ = 0;
		historyValid_ = false;
	}

	bool OpenGLFilterEffect::ResizeTargets(int width, int height)
	{
		if(sceneTexture_ && width_ == width && height_ == height)
			return true;

		ReleaseTargets();
		width_ = width;
		height_ = height;
		quarterWidth_ = std::max(1, width / 4);
		quarterHeight_ = std::max(1, height / 4);

		glGenTextures(1, &sceneTexture_);
		glGenFramebuffers(1, &sceneFramebuffer_);
		glGenTextures(2, historyTextures_);
		glGenFramebuffers(2, historyFramebuffers_);
		glGenTextures(1, &quarterTexture_);
		glGenFramebuffers(1, &quarterFramebuffer_);
		if(!sceneTexture_ || !sceneFramebuffer_ || !historyTextures_[0] ||
			!historyTextures_[1] || !historyFramebuffers_[0] ||
			!historyFramebuffers_[1] || !quarterTexture_ || !quarterFramebuffer_)
		{
			ReleaseTargets();
			return false;
		}

		AllocateTexture(sceneTexture_, width, height);
		AllocateTexture(historyTextures_[0], width, height);
		AllocateTexture(historyTextures_[1], width, height);
		AllocateTexture(quarterTexture_, quarterWidth_, quarterHeight_);
		const bool complete = AttachTarget(sceneFramebuffer_, sceneTexture_, "scene") &&
			AttachTarget(historyFramebuffers_[0], historyTextures_[0], "history 0") &&
			AttachTarget(historyFramebuffers_[1], historyTextures_[1], "history 1") &&
			AttachTarget(quarterFramebuffer_, quarterTexture_, "quarter-size");
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		if(!complete)
		{
			ReleaseTargets();
			return false;
		}
		return true;
	}

	void OpenGLFilterEffect::SetSettings(const FilterEffectSettings &settings)
	{
		const bool motionWasEnabled = settings_.motionBlur;
		settings_ = settings;
		settings_.motionAlpha = std::clamp(settings.motionAlpha, 0.0f, 1.0f);
		settings_.brightContrastAlpha = std::clamp(settings.brightContrastAlpha, 0.0f, 1.0f);
		if(settings_.motionBlur && !motionWasEnabled)
			historyValid_ = false;
		if(!settings_.motionBlur)
			historyValid_ = false;
	}

	void OpenGLFilterEffect::SetBrightContrastAlpha(unsigned int alpha)
	{
		settings_.brightContrastAlpha = static_cast<float>(std::min(alpha, 255u)) / 255.0f;
	}

	bool OpenGLFilterEffect::BeginScene(OpenGLRenderBackend *backend, OpenGLRenderBackend *,
		int width, int height, const float clearColor[4])
	{
		if(!backend || !clearColor)
			return false;
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		backend->Resize(width, height);
		backend->Clear(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
		return true;
	}

	void OpenGLFilterEffect::ClearDepth(OpenGLRenderBackend *backend)
	{
		if(backend)
			backend->ClearDepth();
	}

	void OpenGLFilterEffect::DrawPass(GLuint target, int width, int height,
		GLuint primary, GLuint secondary, int mode)
	{
		glBindFramebuffer(GL_FRAMEBUFFER, target);
		glViewport(0, 0, width, height);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, primary);
		glActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, secondary);
		glUniform1i(modeUniform_, mode);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}

	void OpenGLFilterEffect::Apply(OpenGLRenderBackend *, void *, int width, int height)
	{
		if(!program_ || width <= 0 || height <= 0 ||
			(!settings_.motionBlur && !settings_.brightContrast))
			return;
		if(!ResizeTargets(width, height))
			return;

		// Preserve the complete scene before any pass writes back to the default
		// framebuffer. UI is submitted only after this composition.
		glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneFramebuffer_);
		glBlitFramebuffer(0, 0, width, height, 0, 0, width, height,
			GL_COLOR_BUFFER_BIT, GL_NEAREST);

		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
		glDisable(GL_BLEND);
		glDisable(GL_CULL_FACE);
		glUseProgram(program_);
		glUniform1i(primarySampler_, 0);
		glUniform1i(secondarySampler_, 1);
		glUniform4f(controls_, settings_.motionAlpha,
			settings_.brightContrastAlpha, 1.0f / width, 1.0f / height);

		GLuint basis = sceneTexture_;
		if(settings_.motionBlur)
		{
			const int historyWrite = historyValid_ ? 1 - historyRead_ : historyRead_;
			DrawPass(historyFramebuffers_[historyWrite], width, height,
				sceneTexture_, historyTextures_[historyRead_], historyValid_ ? 1 : 0);
			historyRead_ = historyWrite;
			historyValid_ = true;
			basis = historyTextures_[historyRead_];
		}

		if(settings_.brightContrast)
		{
			DrawPass(quarterFramebuffer_, quarterWidth_, quarterHeight_, basis, 0, 0);
			DrawPass(0, width, height, basis, quarterTexture_, 2);
		}
		else
		{
			DrawPass(0, width, height, basis, 0, 0);
		}

		glActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, 0);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, 0);
		glUseProgram(0);
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glDepthMask(GL_TRUE);
		glEnable(GL_DEPTH_TEST);
	}
}
}
