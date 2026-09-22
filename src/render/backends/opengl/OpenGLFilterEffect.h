#pragma once
#include <cstdint>

#include "render/passes/FilterEffectSettings.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLHeaders.h"

namespace Priston
{
namespace Render
{
	class OpenGLFilterEffect
	{
	public:
		bool Initialize(OpenGLRenderBackend *backend);
		void Shutdown();
		bool BeginScene(OpenGLRenderBackend *, OpenGLRenderBackend *, int, int, const float clearColor[4]);
		void ClearDepth(OpenGLRenderBackend *backend);
		void Apply(OpenGLRenderBackend *, void *, int width, int height);
		void SetBrightContrastAlpha(unsigned int alpha);
		void SetSettings(const FilterEffectSettings &settings);
		const FilterEffectSettings &Settings() const { return settings_; }
		unsigned int SampleCount() const { return sampleCount_; }
		std::uint64_t OptionalTargetTexels() const
		{
			return (historyFramebuffers_[1] ? std::uint64_t(width_) * height_ * 2 : 0) +
				(quarterFramebuffer_ ? std::uint64_t(quarterWidth_) * quarterHeight_ : 0);
		}

	private:
		bool ResizeTargets(int width, int height);
		void ReleaseTargets();
		void EnsureEffectTargets();
		void DrawPass(GLuint target, int width, int height, GLuint primary,
			GLuint secondary, int mode);

		FilterEffectSettings settings_;
		GLuint program_ = 0;
		GLuint sceneTexture_ = 0;
		GLuint sceneFramebuffer_ = 0;
		GLuint historyTextures_[2] = {};
		GLuint historyFramebuffers_[2] = {};
		GLuint quarterTexture_ = 0;
		GLuint quarterFramebuffer_ = 0;
		GLint controls_ = -1;
		GLint primarySampler_ = -1;
		GLint secondarySampler_ = -1;
		GLint modeUniform_ = -1;
		int width_ = 0;
		int height_ = 0;
		int quarterWidth_ = 0;
		int quarterHeight_ = 0;
		int historyRead_ = 0;
		bool historyValid_ = false;
		bool historyAllocationAttempted_ = false;
		bool quarterAllocationAttempted_ = false;
		unsigned int sampleCount_ = 1;
	};
}
}
