#include "render/backends/opengl/OpenGLFilterEffect.h"
#include "render/CompiledShaders.h"
#include "render/backends/opengl/OpenGLShaders.h"

#include <algorithm>

#include "core/diagnostics/Log.h"

#ifndef GL_TEXTURE_3D
#define GL_TEXTURE_3D 0x806F
#endif

namespace Priston
{
namespace Render
{
	namespace
	{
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
		program_ = LinkOpenGLProgram(CompiledShaders::FullscreenVertex, CompiledShaders::FilterFragment, "filter");
		glGenBuffers(1, &constantBuffer_);
		if(!program_ || !constantBuffer_ ||
			!CheckOpenGLUniformBlock(program_, "filter", "FilterConstants", sizeof(FilterShaderConstants)))
		{
			Shutdown();
			return false;
		}
		glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, sizeof(FilterShaderConstants), nullptr, GL_STREAM_DRAW);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		return true;
	}

	void OpenGLFilterEffect::SetColorGrading(OpenGLRenderBackend *, const ColorGradingTable &table)
	{
		grading_ = table;
		if(!grading_.Valid())
		{
			if(gradingTexture_)
				glDeleteTextures(1, &gradingTexture_);
			gradingTexture_ = 0;
			return;
		}
		if(!gradingTexture_)
			glGenTextures(1, &gradingTexture_);
		GLint previous = 0;
		glGetIntegerv(0x806A, &previous); // GL_TEXTURE_BINDING_3D
		glBindTexture(GL_TEXTURE_3D, gradingTexture_);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
		glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, grading_.size, grading_.size, grading_.size, 0, GL_RGBA,
			GL_UNSIGNED_BYTE, grading_.rgba.data());
		glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
		glBindTexture(GL_TEXTURE_3D, static_cast<GLuint>(previous));
	}

	void OpenGLFilterEffect::Shutdown()
	{
		sampleCount_ = 1;
		ReleaseTargets();
		if(program_)
			glDeleteProgram(program_);
		program_ = 0;
		if(constantBuffer_)
			glDeleteBuffers(1, &constantBuffer_);
		constantBuffer_ = 0;
		if(gradingTexture_)
			glDeleteTextures(1, &gradingTexture_);
		gradingTexture_ = 0;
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
		layerAllocationAttempted_ = false;
		ReleaseOverlayTargets();
		if(layerFramebuffers_[0]) glDeleteFramebuffers(2, layerFramebuffers_);
		if(layerTextures_[0]) glDeleteTextures(2, layerTextures_);
		layerFramebuffers_[0] = layerFramebuffers_[1] = layerTextures_[0] = layerTextures_[1] = 0;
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

	void OpenGLFilterEffect::EnsureEffectTargets(int width, int height)
	{
		if(historyFramebuffers_[1] && (historyWidth_ != width || historyHeight_ != height))
		{
			glDeleteFramebuffers(2, historyFramebuffers_);
			glDeleteTextures(2, historyTextures_);
			historyTextures_[0] = historyTextures_[1] = 0;
			historyFramebuffers_[0] = historyFramebuffers_[1] = 0;
			historyAllocationAttempted_ = historyValid_ = false;
		}
		if(settings_.motionBlur && !historyAllocationAttempted_)
		{
			historyAllocationAttempted_ = true;
			historyWidth_ = width;
			historyHeight_ = height;
			glGenTextures(2, historyTextures_);
			glGenFramebuffers(2, historyFramebuffers_);
			bool complete = true;
			for(unsigned index = 0; index < 2; ++index)
			{
				if(!historyTextures_[index] || !historyFramebuffers_[index]) { complete = false; break; }
				AllocateTexture(historyTextures_[index], width, height);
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
				AllocateTexture(adaptationLevelTextures_[level], kAdaptationLevelChain[level].width,
					kAdaptationLevelChain[level].height);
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
		sceneWidth_ = width;
		sceneHeight_ = height;
		hdrScene_ = program_ && ResizeTargets(width, height);
		// The scene may be smaller than the presentation (RenderScale); only a
		// scene drawn into the presentation itself takes its size.
		if(!hdrScene_ && !backend->Resize(width, height)) return false;
		sceneResolved_ = false;
		overlayActive_ = false;
		sampleCount_ = hdrScene_ ? targetSamples_ : backend->SampleCount();
		float clear[4] = {clearColor[0], clearColor[1], clearColor[2], clearColor[3]};
		if(hdrScene_)
		{
			glBindFramebuffer(GL_FRAMEBUFFER, sceneMultisampleFramebuffer_);
			glViewport(0, 0, width, height);
			// The clear color is display-referred, like every draw's result.
			DisplayToScene(clearColor, clear);
		}
		backend->Clear(clear[0], clear[1], clear[2], clear[3]);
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
			for(std::size_t pixel = 0; pixel < pixels.size(); pixel += 4)
				PresentedSceneByteColor(&pixels[pixel], hdrScene_, hdr_, grading_, &rgba[pixel]);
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
		glActiveTexture(GL_TEXTURE4);
		glBindTexture(GL_TEXTURE_3D, gradingTexture_);
		const GLuint overlays = mode == 6 ? overlayTexture_ : 0;
		glActiveTexture(GL_TEXTURE5);
		glBindTexture(GL_TEXTURE_2D, overlays);
		FilterShaderConstants constants = {};
		constants.controls[0] = settings_.motionAlpha;
		constants.controls[1] = settings_.brightContrastAlpha;
		constants.controls[2] = 1.0f / static_cast<float>(width_);
		constants.controls[3] = 1.0f / static_cast<float>(height_);
		constants.passMode = mode;
		constants.sourceTexel[0] = 1.0f / static_cast<float>(std::max(sourceWidth, 1));
		constants.sourceTexel[1] = 1.0f / static_cast<float>(std::max(sourceHeight, 1));
		constants.sourceTexel[2] = 1.0f / static_cast<float>(std::max(width, 1));
		constants.sourceTexel[3] = 1.0f / static_cast<float>(std::max(height, 1));
		std::copy(std::begin(adaptParameters_), std::end(adaptParameters_), constants.adaptParameters);
		constants.toneParameters[0] = hdr_.exposure;
		constants.toneParameters[1] = hdr_.neutralToe ? 1.0f : 0.0f;
		constants.toneParameters[2] = bloom && bloomLevels_ ? hdr_.bloomIntensity / static_cast<float>(bloomLevels_) : 0.0f;
		constants.toneParameters[3] = secondary ? 1.0f : 0.0f;
		constants.bloomParameters[0] = hdr_.bloomThreshold;
		constants.bloomParameters[1] = hdr_.bloomKnee;
		constants.bloomParameters[2] = kAdaptationHistogramMinLog;
		constants.bloomParameters[3] = kAdaptationHistogramMaxLog;
		if(gradingTexture_ && grading_.Valid())
		{
			constants.gradeParameters[0] = grading_.strength;
			constants.gradeParameters[1] = static_cast<float>(grading_.size);
		}
		constants.gradeParameters[2] = mode == 6 ? sharpening_ : 0.0f;
		constants.gradeParameters[3] = overlays ? 1.0f : 0.0f;
		PopulateOutputParameters(hdr_, mode, bloom != 0, bloomLevels_, constants.outputParameters);
		PopulateMesopicParameters(hdr_, mode, constants.mesopicParameters);
		PopulateLensParameters(hdr_, mode, constants.lensParameters);
		glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
		glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(constants), &constants);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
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
		adaptParameters_[2] = hdr_.adaptationLowPercentile;
		adaptParameters_[3] = hdr_.adaptationHighPercentile;
		for(unsigned int level = 0; level < kAdaptationLevels; ++level)
		{
			const auto &step = kAdaptationLevelChain[level];
			// The trimmed mean reads the histogram and the level it counts.
			DrawPass(adaptationLevelFramebuffers_[level], step.width, step.height,
				level ? adaptationLevelTextures_[level - 1] : basis, step.pass == 11 ? adaptationLevelTextures_[1] : 0,
				step.pass,
				level ? kAdaptationLevelChain[level - 1].width : width_,
				level ? kAdaptationLevelChain[level - 1].height : height_);
		}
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

	GLuint OpenGLFilterEffect::ResolveScene(OpenGLRenderBackend *)
	{
		if(!hdrScene_)
			return 0;
		if(!sceneResolved_)
		{
			GLint draw = 0, read = 0;
			glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
			glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
			glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneMultisampleFramebuffer_);
			glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneFramebuffer_);
			glBlitFramebuffer(0, 0, width_, height_, 0, 0, width_, height_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
			glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(draw));
			glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(read));
			sceneResolved_ = true;
		}
		return sceneTexture_;
	}

	bool OpenGLFilterEffect::EnsureLayerTargets()
	{
		if(layerFramebuffers_[1] || layerAllocationAttempted_)
			return layerFramebuffers_[1] != 0;
		layerAllocationAttempted_ = true;
		GLint activeTexture = 0, textureBinding = 0, framebuffer = 0;
		glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
		glActiveTexture(GL_TEXTURE0);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &textureBinding);
		glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);
		glGenTextures(2, layerTextures_);
		glGenFramebuffers(2, layerFramebuffers_);
		bool complete = true;
		for(unsigned int index = 0; complete && index < 2; ++index)
		{
			AllocateTexture(layerTextures_[index], width_, height_);
			complete = AttachTarget(layerFramebuffers_[index], layerTextures_[index], "world layer");
		}
		glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(framebuffer));
		glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(textureBinding));
		glActiveTexture(static_cast<GLenum>(activeTexture));
		if(!complete)
		{
			glDeleteFramebuffers(2, layerFramebuffers_);
			glDeleteTextures(2, layerTextures_);
			layerFramebuffers_[0] = layerFramebuffers_[1] = layerTextures_[0] = layerTextures_[1] = 0;
			Log::getInstance()->output(LOG_ERROR, "OpenGL world layer allocation failed");
		}
		return complete;
	}

	bool OpenGLFilterEffect::EnsureOverlayTargets(int width, int height)
	{
		if(overlayFramebuffers_[2] && overlayWidth_ == width && overlayHeight_ == height)
			return true;
		ReleaseOverlayTargets();
		GLint activeTexture = 0, textureBinding = 0, framebuffer = 0, renderbuffer = 0;
		glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
		glActiveTexture(GL_TEXTURE0);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &textureBinding);
		glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);
		glGetIntegerv(GL_RENDERBUFFER_BINDING, &renderbuffer);
		glGenTextures(3, overlayTextures_);
		glGenFramebuffers(3, overlayFramebuffers_);
		glGenRenderbuffers(1, &overlayDepthBuffer_);
		glBindRenderbuffer(GL_RENDERBUFFER, overlayDepthBuffer_);
		glRenderbufferStorageMultisample(GL_RENDERBUFFER, 0, GL_DEPTH24_STENCIL8, width, height);
		bool complete = overlayDepthBuffer_ != 0;
		for(unsigned int index = 0; complete && index < 3; ++index)
		{
			AllocateTexture(overlayTextures_[index], width, height);
			complete = AttachTarget(overlayFramebuffers_[index], overlayTextures_[index], "overlay");
		}
		if(complete)
		{
			glBindFramebuffer(GL_FRAMEBUFFER, overlayFramebuffers_[0]);
			glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, overlayDepthBuffer_);
			complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
		}
		glBindRenderbuffer(GL_RENDERBUFFER, static_cast<GLuint>(renderbuffer));
		glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(framebuffer));
		glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(textureBinding));
		glActiveTexture(static_cast<GLenum>(activeTexture));
		if(!complete)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL overlay targets %dx%d allocation failed", width, height);
			ReleaseOverlayTargets();
			return false;
		}
		overlayWidth_ = width;
		overlayHeight_ = height;
		return true;
	}

	void OpenGLFilterEffect::ReleaseOverlayTargets()
	{
		if(overlayFramebuffers_[0]) glDeleteFramebuffers(3, overlayFramebuffers_);
		if(overlayTextures_[0]) glDeleteTextures(3, overlayTextures_);
		if(overlayDepthBuffer_) glDeleteRenderbuffers(1, &overlayDepthBuffer_);
		std::fill(std::begin(overlayFramebuffers_), std::end(overlayFramebuffers_), 0u);
		std::fill(std::begin(overlayTextures_), std::end(overlayTextures_), 0u);
		overlayDepthBuffer_ = 0;
		overlayWidth_ = overlayHeight_ = 0;
		overlayActive_ = false;
	}

	bool OpenGLFilterEffect::CaptureWorldLayer(OpenGLRenderBackend *, int outputWidth, int outputHeight)
	{
		if(!hdrScene_ || !EnsureLayerTargets())
			return false;
		GLint draw = 0, read = 0;
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
		glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
		const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
		glDisable(GL_SCISSOR_TEST);
		glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneMultisampleFramebuffer_);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, layerFramebuffers_[0]);
		glBlitFramebuffer(0, 0, width_, height_, 0, 0, width_, height_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
		if((outputWidth > width_ || outputHeight > height_) && EnsureOverlayTargets(outputWidth, outputHeight))
		{
			glBindFramebuffer(GL_READ_FRAMEBUFFER, layerFramebuffers_[0]);
			glBindFramebuffer(GL_DRAW_FRAMEBUFFER, overlayFramebuffers_[0]);
			glBlitFramebuffer(0, 0, width_, height_, 0, 0, outputWidth, outputHeight, GL_COLOR_BUFFER_BIT, GL_LINEAR);
			glBindFramebuffer(GL_READ_FRAMEBUFFER, overlayFramebuffers_[0]);
			glBindFramebuffer(GL_DRAW_FRAMEBUFFER, overlayFramebuffers_[1]);
			glBlitFramebuffer(0, 0, outputWidth, outputHeight, 0, 0, outputWidth, outputHeight, GL_COLOR_BUFFER_BIT,
				GL_NEAREST);
			glBindFramebuffer(GL_FRAMEBUFFER, overlayFramebuffers_[0]);
			glViewport(0, 0, outputWidth, outputHeight);
			GLboolean depthMask = GL_TRUE;
			glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
			glDepthMask(GL_TRUE);
			glClearDepth(1.0);
			glClear(GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
			glDepthMask(depthMask);
			overlayActive_ = true;
		}
		else
		{
			glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(draw));
			glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(read));
		}
		if(scissor) glEnable(GL_SCISSOR_TEST);
		return true;
	}

	GLuint OpenGLFilterEffect::SeparateOverlays(OpenGLRenderBackend *context)
	{
		const bool overlay = overlayActive_ && program_;
		if(!overlay && (!program_ || !layerFramebuffers_[1] || !ResolveScene()))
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
		if(overlay)
			DrawPass(overlayFramebuffers_[2], overlayWidth_, overlayHeight_, overlayTextures_[0], overlayTextures_[1], 12,
				overlayWidth_, overlayHeight_);
		else
			DrawPass(layerFramebuffers_[1], width_, height_, sceneTexture_, layerTextures_[0], 12, width_, height_);
		for(unsigned int unit = 0; unit < 2; ++unit)
		{
			glActiveTexture(GL_TEXTURE0 + unit);
			glBindTexture(GL_TEXTURE_2D, 0);
		}
		glActiveTexture(GL_TEXTURE0);
		glUseProgram(0);
		return overlay ? overlayTextures_[2] : layerTextures_[1];
	}

	void OpenGLFilterEffect::Apply(OpenGLRenderBackend *backend, void *, int width, int height, GLuint basisOverride,
		GLuint overlays)
	{
		const GLuint presentation = backend ? backend->PresentationFramebuffer() : 0;
		if(!program_ || !hdrScene_ || width <= 0 || height <= 0)
		{
			glBindFramebuffer(GL_FRAMEBUFFER, presentation);
			return;
		}
		EnsureEffectTargets(width, height);
		ResolveScene();
		sceneResolved_ = false;

		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
		glDisable(GL_BLEND);
		glDisable(GL_CULL_FACE);
		glUseProgram(program_);
		glBindBufferBase(GL_UNIFORM_BUFFER, 0, constantBuffer_);

		GLuint basis = basisOverride ? basisOverride : sceneTexture_;
		if(settings_.motionBlur && historyFramebuffers_[1])
		{
			const int historyWrite = historyValid_ ? 1 - historyRead_ : historyRead_;
			DrawPass(historyFramebuffers_[historyWrite], width, height,
				basis, historyTextures_[historyRead_], historyValid_ ? 1 : 0, width, height);
			historyRead_ = historyWrite;
			historyValid_ = true;
			basis = historyTextures_[historyRead_];
		}

		const bool brightContrast = settings_.brightContrast && quarterFramebuffer_;
		if(brightContrast)
			DrawPass(quarterFramebuffer_, quarterWidth_, quarterHeight_, basis, 0, 0, width, height);
		BeginSpan(GpuProfilePass::Bloom);
		DrawBloom(basis);
		EndSpan(GpuProfilePass::Bloom);
		BeginSpan(GpuProfilePass::Adaptation);
		const GLuint adaptation = DrawAdaptation(basis);
		EndSpan(GpuProfilePass::Adaptation);
		adaptParameters_[0] = adaptParameters_[1] = 0.0f;
		adaptParameters_[2] = adaptation ? hdr_.adaptationMinimum : 0.0f;
		adaptParameters_[3] = adaptation ? hdr_.adaptationMaximum : 0.0f;
		overlayTexture_ = overlays;
		BeginSpan(GpuProfilePass::Composition);
		DrawPass(presentation, width, height, basis, brightContrast ? quarterTexture_ : 0, 6, width, height,
			bloomLevels_ ? bloomTextures_[0] : 0, adaptation);
		EndSpan(GpuProfilePass::Composition);
		overlayTexture_ = 0;
		std::fill(std::begin(adaptParameters_), std::end(adaptParameters_), 0.0f);

		glActiveTexture(GL_TEXTURE5);
		glBindTexture(GL_TEXTURE_2D, 0);
		glActiveTexture(GL_TEXTURE4);
		glBindTexture(GL_TEXTURE_3D, 0);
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
