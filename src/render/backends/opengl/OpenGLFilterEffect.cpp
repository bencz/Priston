#include "render/backends/opengl/OpenGLFilterEffect.h"
#include "priston_render_shaders.h"

#include <algorithm>

#include "core/diagnostics/Log.h"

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
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0,
				GL_RGBA, GL_HALF_FLOAT, nullptr);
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

	bool OpenGLFilterEffect::Initialize(OpenGLRenderBackend *, unsigned int multisampleLimit)
	{
		Shutdown();
		multisampleLimit_ = std::clamp(multisampleLimit, 1u, 8u);
		sampleCap_ = multisampleLimit_;
		failedWidth_ = failedHeight_ = 0;
		failedCap_ = 0;
		const char *vertex = Priston::Render::EmbeddedShaders::opengl_filter_vertex;
		const char *fragment = Priston::Render::EmbeddedShaders::opengl_filter_fragment;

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
		bloomSampler_ = glGetUniformLocation(program_, "bloomTexture");
		modeUniform_ = glGetUniformLocation(program_, "passMode");
		sourceTexel_ = glGetUniformLocation(program_, "sourceTexel");
		toneParameters_ = glGetUniformLocation(program_, "toneParameters");
		bloomParameters_ = glGetUniformLocation(program_, "bloomParameters");
		adaptationSampler_ = glGetUniformLocation(program_, "adaptationTexture");
		adaptParametersUniform_ = glGetUniformLocation(program_, "adaptParameters");
		if(controls_ < 0 || primarySampler_ < 0 || secondarySampler_ < 0 || bloomSampler_ < 0 || modeUniform_ < 0 ||
			sourceTexel_ < 0 || toneParameters_ < 0 || bloomParameters_ < 0 || adaptationSampler_ < 0 ||
			adaptParametersUniform_ < 0)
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
		sampleCount_ = 1;
		ReleaseTargets();
		if(program_)
			glDeleteProgram(program_);
		program_ = 0;
		controls_ = primarySampler_ = secondarySampler_ = bloomSampler_ = modeUniform_ = -1;
		sourceTexel_ = toneParameters_ = bloomParameters_ = adaptationSampler_ = adaptParametersUniform_ = -1;
	}

	void OpenGLFilterEffect::ReleaseBloom()
	{
		glDeleteFramebuffers(kMaxBloomLevels, bloomFramebuffers_);
		glDeleteTextures(kMaxBloomLevels, bloomTextures_);
		std::fill(std::begin(bloomFramebuffers_), std::end(bloomFramebuffers_), 0u);
		std::fill(std::begin(bloomTextures_), std::end(bloomTextures_), 0u);
		bloomLevels_ = 0;
	}

	void OpenGLFilterEffect::ReleaseAdaptation()
	{
		glDeleteFramebuffers(kAdaptationLevels, adaptationLevelFramebuffers_);
		glDeleteTextures(kAdaptationLevels, adaptationLevelTextures_);
		glDeleteFramebuffers(2, adaptationFramebuffers_);
		glDeleteTextures(2, adaptationTextures_);
		std::fill(std::begin(adaptationLevelFramebuffers_), std::end(adaptationLevelFramebuffers_), 0u);
		std::fill(std::begin(adaptationLevelTextures_), std::end(adaptationLevelTextures_), 0u);
		std::fill(std::begin(adaptationFramebuffers_), std::end(adaptationFramebuffers_), 0u);
		std::fill(std::begin(adaptationTextures_), std::end(adaptationTextures_), 0u);
		adaptationRead_ = 0;
		adaptationValid_ = false;
		adaptationAllocationAttempted_ = false;
	}

	void OpenGLFilterEffect::ReleaseTargets()
	{
		historyAllocationAttempted_ = quarterAllocationAttempted_ = bloomAllocationAttempted_ = false;
		ReleaseBloom();
		ReleaseAdaptation();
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
		if(sceneMultisampleFramebuffer_)
			glDeleteFramebuffers(1, &sceneMultisampleFramebuffer_);
		if(sceneColorBuffer_)
			glDeleteRenderbuffers(1, &sceneColorBuffer_);
		if(sceneDepthBuffer_)
			glDeleteRenderbuffers(1, &sceneDepthBuffer_);
		sceneColorBuffer_ = sceneDepthBuffer_ = sceneMultisampleFramebuffer_ = 0;
		sceneTexture_ = 0;
		sceneFramebuffer_ = 0;
		historyTextures_[0] = historyTextures_[1] = 0;
		historyFramebuffers_[0] = historyFramebuffers_[1] = 0;
		quarterTexture_ = 0;
		quarterFramebuffer_ = 0;
		width_ = height_ = quarterWidth_ = quarterHeight_ = 0;
		targetSamples_ = 0;
		historyRead_ = 0;
		historyValid_ = false;
	}

	bool OpenGLFilterEffect::ResizeTargets(int width, int height)
	{
		const unsigned int cap = std::min(multisampleLimit_, sampleCap_);
		if(sceneMultisampleFramebuffer_ && width_ == width && height_ == height && allocatedCap_ == cap)
			return true;
		if(width == failedWidth_ && height == failedHeight_ && cap == failedCap_)
			return false;
		GLint maxSamples = 1;
		glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
		for(unsigned int samples = cap; samples >= 1; samples >>= 1)
		{
			if(samples > 1 && static_cast<GLint>(samples) > maxSamples)
				continue;
			if(AllocateScene(width, height, samples))
			{
				failedWidth_ = failedHeight_ = 0;
				failedCap_ = 0;
				allocatedCap_ = cap;
				return true;
			}
		}
		failedWidth_ = width;
		failedHeight_ = height;
		failedCap_ = cap;
		return false;
	}

	bool OpenGLFilterEffect::AllocateScene(int width, int height, unsigned int samples)
	{
		ReleaseTargets();
		width_ = width;
		height_ = height;
		targetSamples_ = samples;
		quarterWidth_ = std::max(1, width / 4);
		quarterHeight_ = std::max(1, height / 4);

		glGenRenderbuffers(1, &sceneColorBuffer_);
		glGenRenderbuffers(1, &sceneDepthBuffer_);
		glGenFramebuffers(1, &sceneMultisampleFramebuffer_);
		glGenTextures(1, &sceneTexture_);
		glGenFramebuffers(1, &sceneFramebuffer_);
		if(!sceneColorBuffer_ || !sceneDepthBuffer_ || !sceneMultisampleFramebuffer_ || !sceneTexture_ || !sceneFramebuffer_)
		{
			ReleaseTargets();
			return false;
		}
		const GLsizei storedSamples = samples > 1 ? static_cast<GLsizei>(samples) : 0;
		glBindRenderbuffer(GL_RENDERBUFFER, sceneColorBuffer_);
		glRenderbufferStorageMultisample(GL_RENDERBUFFER, storedSamples, GL_RGBA16F, width, height);
		glBindRenderbuffer(GL_RENDERBUFFER, sceneDepthBuffer_);
		glRenderbufferStorageMultisample(GL_RENDERBUFFER, storedSamples, GL_DEPTH24_STENCIL8, width, height);
		glBindRenderbuffer(GL_RENDERBUFFER, 0);
		glBindFramebuffer(GL_FRAMEBUFFER, sceneMultisampleFramebuffer_);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, sceneColorBuffer_);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, sceneDepthBuffer_);
		bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
		if(!complete)
			Log::getInstance()->output(LOG_ERROR, "OpenGL HDR scene framebuffer is incomplete (samples=%u)", samples);
		AllocateTexture(sceneTexture_, width, height);
		complete = complete && AttachTarget(sceneFramebuffer_, sceneTexture_, "scene");
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		if(!complete)
		{
			ReleaseTargets();
			return false;
		}
		return true;
	}

	void OpenGLFilterEffect::EnsureEffectTargets()
	{
		if(settings_.motionBlur && !historyAllocationAttempted_)
		{
			historyAllocationAttempted_ = true;
			glGenTextures(2, historyTextures_);
			glGenFramebuffers(2, historyFramebuffers_);
			bool complete = true;
			for(unsigned index = 0; index < 2; ++index)
			{
				if(!historyTextures_[index] || !historyFramebuffers_[index]) { complete = false; break; }
				AllocateTexture(historyTextures_[index], width_, height_);
				if(!AttachTarget(historyFramebuffers_[index], historyTextures_[index], "history"))
				{ complete = false; break; }
			}
			if(!complete)
			{
				glDeleteTextures(2, historyTextures_);
				glDeleteFramebuffers(2, historyFramebuffers_);
				historyTextures_[0] = historyTextures_[1] = 0;
				historyFramebuffers_[0] = historyFramebuffers_[1] = 0;
				Log::getInstance()->output(LOG_ERROR, "OpenGL motion accumulation allocation failed");
			}
		}
		if(settings_.brightContrast && !quarterAllocationAttempted_)
		{
			quarterAllocationAttempted_ = true;
			glGenTextures(1, &quarterTexture_);
			glGenFramebuffers(1, &quarterFramebuffer_);
			bool complete = quarterTexture_ && quarterFramebuffer_;
			if(complete)
			{
				AllocateTexture(quarterTexture_, quarterWidth_, quarterHeight_);
				complete = AttachTarget(quarterFramebuffer_, quarterTexture_, "quarter-size");
			}
			if(!complete)
			{
				if(quarterTexture_) glDeleteTextures(1, &quarterTexture_);
				if(quarterFramebuffer_) glDeleteFramebuffers(1, &quarterFramebuffer_);
				quarterTexture_ = quarterFramebuffer_ = 0;
				Log::getInstance()->output(LOG_ERROR, "OpenGL glow allocation failed");
			}
		}
		if(hdr_.bloomIntensity > 0.0f && !bloomAllocationAttempted_)
		{
			bloomAllocationAttempted_ = true;
			const unsigned int levels = BloomLevelCount(width_, height_);
			glGenTextures(static_cast<GLsizei>(levels), bloomTextures_);
			glGenFramebuffers(static_cast<GLsizei>(levels), bloomFramebuffers_);
			for(unsigned int level = 0; level < levels; ++level)
			{
				int levelWidth = 0, levelHeight = 0;
				BloomLevelSize(width_, height_, level, &levelWidth, &levelHeight);
				if(!bloomTextures_[level] || !bloomFramebuffers_[level])
				{
					ReleaseBloom();
					break;
				}
				AllocateTexture(bloomTextures_[level], levelWidth, levelHeight);
				if(!AttachTarget(bloomFramebuffers_[level], bloomTextures_[level], "bloom"))
				{
					ReleaseBloom();
					Log::getInstance()->output(LOG_ERROR, "OpenGL bloom allocation failed");
					break;
				}
				bloomLevels_ = level + 1;
			}
		}
		if(hdr_.eyeAdaptation && !adaptationAllocationAttempted_)
		{
			adaptationAllocationAttempted_ = true;
			glGenTextures(kAdaptationLevels, adaptationLevelTextures_);
			glGenFramebuffers(kAdaptationLevels, adaptationLevelFramebuffers_);
			glGenTextures(2, adaptationTextures_);
			glGenFramebuffers(2, adaptationFramebuffers_);
			bool complete = true;
			for(unsigned int level = 0; level < kAdaptationLevels && complete; ++level)
			{
				complete = adaptationLevelTextures_[level] && adaptationLevelFramebuffers_[level];
				if(!complete) break;
				AllocateTexture(adaptationLevelTextures_[level], kAdaptationLevelSizes[level], kAdaptationLevelSizes[level]);
				complete = AttachTarget(adaptationLevelFramebuffers_[level], adaptationLevelTextures_[level], "adaptation");
			}
			for(int index = 0; index < 2 && complete; ++index)
			{
				complete = adaptationTextures_[index] && adaptationFramebuffers_[index];
				if(!complete) break;
				AllocateTexture(adaptationTextures_[index], 1, 1);
				complete = AttachTarget(adaptationFramebuffers_[index], adaptationTextures_[index], "adaptation");
			}
			if(!complete)
			{
				ReleaseAdaptation();
				adaptationAllocationAttempted_ = true;
				Log::getInstance()->output(LOG_ERROR, "OpenGL eye adaptation allocation failed");
			}
		}
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
	}

	void OpenGLFilterEffect::SetSettings(const FilterEffectSettings &settings)
	{
		ApplyFilterSettings(settings, settings_, historyValid_);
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
		glBindFramebuffer(GL_FRAMEBUFFER, backend->PresentationFramebuffer());
		if(!backend->Resize(width, height)) return false;
		sceneWidth_ = width;
		sceneHeight_ = height;
		hdrScene_ = program_ && ResizeTargets(width, height);
		sampleCount_ = hdrScene_ ? targetSamples_ : backend->SampleCount();
		if(hdrScene_)
		{
			glBindFramebuffer(GL_FRAMEBUFFER, sceneMultisampleFramebuffer_);
			glViewport(0, 0, width, height);
		}
		backend->Clear(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
		return true;
	}

	void OpenGLFilterEffect::ClearDepth(OpenGLRenderBackend *backend)
	{
		if(backend)
			backend->ClearDepth();
	}

	bool OpenGLFilterEffect::ReadScene(OpenGLRenderBackend *backend, OpenGLRenderBackend *,
		std::vector<unsigned char> &rgba, int &width, int &height)
	{
		if(sceneWidth_ <= 0 || sceneHeight_ <= 0)
			return false;
		GLint priorRead = 0, priorDraw = 0, priorTexture = 0;
		glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &priorRead);
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &priorDraw);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &priorTexture);
		GLuint target = 0, color = 0;
		glGenFramebuffers(1, &target);
		glGenTextures(1, &color);
		AllocateTexture(color, sceneWidth_, sceneHeight_);
		const bool complete = AttachTarget(target, color, "readback");
		if(complete)
		{
			width = sceneWidth_;
			height = sceneHeight_;
			glBindFramebuffer(GL_READ_FRAMEBUFFER, hdrScene_ ? sceneMultisampleFramebuffer_ :
				backend ? backend->PresentationFramebuffer() : 0);
			glBindFramebuffer(GL_DRAW_FRAMEBUFFER, target);
			glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
			glBindFramebuffer(GL_READ_FRAMEBUFFER, target);
			glPixelStorei(GL_PACK_ALIGNMENT, 4);
			std::vector<float> pixels(static_cast<std::size_t>(width) * height * 4);
			glReadPixels(0, 0, width, height, GL_RGBA, GL_FLOAT, pixels.data());
			rgba.resize(pixels.size());
			const HdrCompositionSettings display = hdrScene_ ? hdr_ : HdrCompositionSettings{};
			for(std::size_t pixel = 0; pixel < pixels.size(); pixel += 4)
				DisplayByteColor(&pixels[pixel], display, &rgba[pixel]);
		}
		glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(priorRead));
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(priorDraw));
		glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(priorTexture));
		glDeleteFramebuffers(1, &target);
		glDeleteTextures(1, &color);
		return complete;
	}

	void OpenGLFilterEffect::DrawPass(GLuint target, int width, int height,
		GLuint primary, GLuint secondary, int mode, int sourceWidth, int sourceHeight, GLuint bloom, GLuint adaptation)
	{
		glBindFramebuffer(GL_FRAMEBUFFER, target);
		glViewport(0, 0, width, height);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, primary);
		glActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, secondary);
		glActiveTexture(GL_TEXTURE2);
		glBindTexture(GL_TEXTURE_2D, bloom);
		glActiveTexture(GL_TEXTURE3);
		glBindTexture(GL_TEXTURE_2D, adaptation);
		glUniform1i(modeUniform_, mode);
		glUniform4f(sourceTexel_, 1.0f / static_cast<float>(std::max(sourceWidth, 1)),
			1.0f / static_cast<float>(std::max(sourceHeight, 1)),
			1.0f / static_cast<float>(std::max(width, 1)), 1.0f / static_cast<float>(std::max(height, 1)));
		glUniform4f(adaptParametersUniform_, adaptParameters_[0], adaptParameters_[1], adaptParameters_[2], adaptParameters_[3]);
		glUniform4f(toneParameters_, hdr_.exposure, hdr_.shoulderStart,
			bloom && bloomLevels_ ? hdr_.bloomIntensity / static_cast<float>(bloomLevels_) : 0.0f,
			secondary ? 1.0f : 0.0f);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}

	void OpenGLFilterEffect::DrawBloom(GLuint basis)
	{
		if(!bloomLevels_)
			return;
		int levelWidth[kMaxBloomLevels] = {}, levelHeight[kMaxBloomLevels] = {};
		for(unsigned int level = 0; level < bloomLevels_; ++level)
			BloomLevelSize(width_, height_, level, &levelWidth[level], &levelHeight[level]);
		DrawPass(bloomFramebuffers_[0], levelWidth[0], levelHeight[0], basis, 0, 3, width_, height_);
		for(unsigned int level = 1; level < bloomLevels_; ++level)
			DrawPass(bloomFramebuffers_[level], levelWidth[level], levelHeight[level],
				bloomTextures_[level - 1], 0, 4, levelWidth[level - 1], levelHeight[level - 1]);
		glEnable(GL_BLEND);
		glBlendFunc(GL_ONE, GL_ONE);
		for(unsigned int level = bloomLevels_ - 1; level > 0; --level)
			DrawPass(bloomFramebuffers_[level - 1], levelWidth[level - 1], levelHeight[level - 1],
				bloomTextures_[level], 0, 5, levelWidth[level], levelHeight[level]);
		glDisable(GL_BLEND);
	}

	GLuint OpenGLFilterEffect::DrawAdaptation(GLuint basis)
	{
		if(!hdr_.eyeAdaptation || !adaptationTextures_[1])
		{
			adaptationValid_ = false;
			return 0;
		}
		std::fill(std::begin(adaptParameters_), std::end(adaptParameters_), 0.0f);
		DrawPass(adaptationLevelFramebuffers_[0], kAdaptationLevelSizes[0], kAdaptationLevelSizes[0],
			basis, 0, 7, width_, height_);
		for(unsigned int level = 1; level < kAdaptationLevels; ++level)
			DrawPass(adaptationLevelFramebuffers_[level], kAdaptationLevelSizes[level], kAdaptationLevelSizes[level],
				adaptationLevelTextures_[level - 1], 0, 8, kAdaptationLevelSizes[level - 1], kAdaptationLevelSizes[level - 1]);
		const int write = 1 - adaptationRead_;
		adaptParameters_[0] = adaptationValid_ ? AdaptationBlend(frameSeconds_, hdr_.adaptationShortSeconds) : 1.0f;
		adaptParameters_[1] = adaptationValid_ ? AdaptationBlend(frameSeconds_, hdr_.adaptationLongSeconds) : 1.0f;
		// A reset reads the current mean as its own history.
		DrawPass(adaptationFramebuffers_[write], 1, 1, adaptationLevelTextures_[kAdaptationLevels - 1],
			adaptationValid_ ? adaptationTextures_[adaptationRead_] : adaptationLevelTextures_[kAdaptationLevels - 1], 9, 1, 1);
		adaptationRead_ = write;
		adaptationValid_ = true;
		return adaptationTextures_[adaptationRead_];
	}

	void OpenGLFilterEffect::Apply(OpenGLRenderBackend *backend, void *, int width, int height)
	{
		const GLuint presentation = backend ? backend->PresentationFramebuffer() : 0;
		if(!program_ || !hdrScene_ || width <= 0 || height <= 0 || width != width_ || height != height_)
		{
			glBindFramebuffer(GL_FRAMEBUFFER, presentation);
			return;
		}
		EnsureEffectTargets();

		glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneMultisampleFramebuffer_);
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
		glUniform1i(bloomSampler_, 2);
		glUniform1i(adaptationSampler_, 3);
		glUniform4f(controls_, settings_.motionAlpha,
			settings_.brightContrastAlpha, 1.0f / width, 1.0f / height);
		glUniform4f(bloomParameters_, hdr_.bloomThreshold, hdr_.bloomKnee, 0.0f, 0.0f);

		GLuint basis = sceneTexture_;
		if(settings_.motionBlur && historyFramebuffers_[1])
		{
			const int historyWrite = historyValid_ ? 1 - historyRead_ : historyRead_;
			DrawPass(historyFramebuffers_[historyWrite], width, height,
				sceneTexture_, historyTextures_[historyRead_], historyValid_ ? 1 : 0, width, height);
			historyRead_ = historyWrite;
			historyValid_ = true;
			basis = historyTextures_[historyRead_];
		}

		const bool brightContrast = settings_.brightContrast && quarterFramebuffer_;
		if(brightContrast)
			DrawPass(quarterFramebuffer_, quarterWidth_, quarterHeight_, basis, 0, 0, width, height);
		DrawBloom(basis);
		const GLuint adaptation = DrawAdaptation(basis);
		adaptParameters_[0] = adaptParameters_[1] = 0.0f;
		adaptParameters_[2] = adaptation ? hdr_.adaptationMinimum : 0.0f;
		adaptParameters_[3] = adaptation ? hdr_.adaptationMaximum : 0.0f;
		DrawPass(presentation, width, height, basis, brightContrast ? quarterTexture_ : 0, 6, width, height,
			bloomLevels_ ? bloomTextures_[0] : 0, adaptation);
		std::fill(std::begin(adaptParameters_), std::end(adaptParameters_), 0.0f);

		glActiveTexture(GL_TEXTURE3);
		glBindTexture(GL_TEXTURE_2D, 0);
		glActiveTexture(GL_TEXTURE2);
		glBindTexture(GL_TEXTURE_2D, 0);
		glActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, 0);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, 0);
		glUseProgram(0);
		glBindFramebuffer(GL_FRAMEBUFFER, presentation);
		glDepthMask(GL_TRUE);
		glEnable(GL_DEPTH_TEST);
	}
}
}
