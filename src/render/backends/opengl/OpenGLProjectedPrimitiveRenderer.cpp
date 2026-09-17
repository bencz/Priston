#include "render/backends/opengl/OpenGLProjectedPrimitiveRenderer.h"
#include "priston_render_shaders.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>

#include "core/diagnostics/Log.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"

namespace Priston
{
namespace Render
{
	namespace
	{
		const char *kVertexShader = Priston::Render::EmbeddedShaders::opengl_projected_vertex;

		const char *kFragmentShader = Priston::Render::EmbeddedShaders::opengl_projected_fragment;

		GLuint Compile(GLenum type, const char *source, const char *label)
		{
			GLuint shader = glCreateShader(type);
			glShaderSource(shader, 1, &source, nullptr);
			glCompileShader(shader);
			GLint compiled = GL_FALSE;
			glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
			if(compiled == GL_TRUE) return shader;
			char log[2048] = {};
			glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL projected primitive %s shader compile failed: %s", label, log);
			glDeleteShader(shader);
			return 0;
		}

		GLint AddressMode(UiAddressMode mode)
		{
			switch(mode)
			{
			case UiAddressMode::Wrap: return GL_REPEAT;
			case UiAddressMode::Mirror: return GL_MIRRORED_REPEAT;
			case UiAddressMode::Clamp:
			default: return GL_CLAMP_TO_EDGE;
			}
		}

		void SetBlendMode(UiBlendMode mode)
		{
			switch(mode)
			{
			case UiBlendMode::Opaque: glDisable(GL_BLEND); glBlendFunc(GL_ONE, GL_ZERO); break;
			case UiBlendMode::Color: glEnable(GL_BLEND); glBlendFunc(GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR); break;
			case UiBlendMode::Shadow: glEnable(GL_BLEND); glBlendFunc(GL_ZERO, GL_SRC_COLOR); break;
			case UiBlendMode::Lamp: glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); break;
			case UiBlendMode::AddColor: glEnable(GL_BLEND); glBlendFunc(GL_SRC_COLOR, GL_ONE); break;
			case UiBlendMode::InverseShadow: glEnable(GL_BLEND); glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR); break;
			case UiBlendMode::Alpha:
			default: glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); break;
			}
		}

		float EncodeArgument(const ProjectedTextureArgument &argument)
		{
			unsigned int encoded = static_cast<unsigned int>(argument.source);
			if(argument.complement)
				encoded |= 4u;
			if(argument.alphaReplicate)
				encoded |= 8u;
			return static_cast<float>(encoded);
		}
	}

	OpenGLProjectedPrimitiveRenderer::OpenGLProjectedPrimitiveRenderer()
	{
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			uvAttributes_[stage] = -1;
			textureUniforms_[stage] = -1;
			colorStateUniforms_[stage] = -1;
			alphaStateUniforms_[stage] = -1;
		}
	}

	OpenGLProjectedPrimitiveRenderer::~OpenGLProjectedPrimitiveRenderer()
	{
		Shutdown();
	}

	bool OpenGLProjectedPrimitiveRenderer::Initialize(OpenGLRenderBackend *device)
	{
		if(!device)
			return false;
		Shutdown();
		GLuint vertexShader = Compile(GL_VERTEX_SHADER, kVertexShader, "vertex");
		GLuint fragmentShader = Compile(GL_FRAGMENT_SHADER, kFragmentShader, "fragment");
		if(!vertexShader || !fragmentShader)
		{
			if(vertexShader) glDeleteShader(vertexShader);
			if(fragmentShader) glDeleteShader(fragmentShader);
			return false;
		}
		program_ = glCreateProgram();
		glAttachShader(program_, vertexShader);
		glAttachShader(program_, fragmentShader);
		const char *attributes[] = {"aPosition", "aRhw", "aDiffuse", "aSpecular", "aFogColor", "aFogAmount",
			"aUv0", "aUv1", "aUv2", "aUv3", "aUv4", "aUv5", "aUv6", "aUv7"};
		for(unsigned int index = 0; index < sizeof(attributes) / sizeof(attributes[0]); ++index)
			glBindAttribLocation(program_, index, attributes[index]);
		glLinkProgram(program_);
		glDeleteShader(vertexShader);
		glDeleteShader(fragmentShader);
		GLint linked = GL_FALSE;
		glGetProgramiv(program_, GL_LINK_STATUS, &linked);
		if(linked != GL_TRUE)
		{
			char log[2048] = {};
			glGetProgramInfoLog(program_, sizeof(log), nullptr, log);
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL projected primitive shader link failed: %s", log);
			Shutdown();
			return false;
		}

		positionAttribute_ = glGetAttribLocation(program_, "aPosition");
		rhwAttribute_ = glGetAttribLocation(program_, "aRhw");
		diffuseAttribute_ = glGetAttribLocation(program_, "aDiffuse");
		specularAttribute_ = glGetAttribLocation(program_, "aSpecular");
		fogColorAttribute_ = glGetAttribLocation(program_, "aFogColor");
		fogAmountAttribute_ = glGetAttribLocation(program_, "aFogAmount");
		orthoUniform_ = glGetUniformLocation(program_, "uOrtho");
		textureFactorUniform_ = glGetUniformLocation(program_, "uTextureFactor");
		alphaRefUniform_ = glGetUniformLocation(program_, "uAlphaRef");
		bool complete = positionAttribute_ >= 0 && rhwAttribute_ >= 0 && diffuseAttribute_ >= 0 &&
			specularAttribute_ >= 0 && fogColorAttribute_ >= 0 && fogAmountAttribute_ >= 0 &&
			orthoUniform_ >= 0 && textureFactorUniform_ >= 0 && alphaRefUniform_ >= 0;
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			char name[32];
			std::snprintf(name, sizeof(name), "aUv%u", stage);
			uvAttributes_[stage] = glGetAttribLocation(program_, name);
			std::snprintf(name, sizeof(name), "uTexture[%u]", stage);
			textureUniforms_[stage] = glGetUniformLocation(program_, name);
			std::snprintf(name, sizeof(name), "uColorState[%u]", stage);
			colorStateUniforms_[stage] = glGetUniformLocation(program_, name);
			std::snprintf(name, sizeof(name), "uAlphaState[%u]", stage);
			alphaStateUniforms_[stage] = glGetUniformLocation(program_, name);
			complete = complete && uvAttributes_[stage] >= 0 && textureUniforms_[stage] >= 0 &&
				colorStateUniforms_[stage] >= 0 && alphaStateUniforms_[stage] >= 0;
		}
		if(!complete)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL projected primitive shader interface is incomplete");
			Shutdown();
			return false;
		}

		glGenVertexArrays(1, &vertexArray_);
		glGenBuffers(1, &vertexBuffer_);
		for(int filter = 0; filter < 2; ++filter)
			for(int addressU = 0; addressU < 3; ++addressU)
				for(int addressV = 0; addressV < 3; ++addressV)
				{
					GLuint &sampler = samplers_[filter][addressU][addressV];
					glGenSamplers(1, &sampler);
					if(!sampler)
					{
						Log::getInstance()->output(LOG_ERROR,
							"OpenGL projected primitive sampler creation failed");
						Shutdown();
						return false;
					}
					const GLint filtering = filter == static_cast<int>(UiSamplingMode::Linear)
						? GL_LINEAR : GL_NEAREST;
					glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, filtering);
					glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, filtering);
					glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S,
						AddressMode(static_cast<UiAddressMode>(addressU)));
					glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T,
						AddressMode(static_cast<UiAddressMode>(addressV)));
				}
		if(!vertexArray_ || !vertexBuffer_)
		{
			Shutdown();
			return false;
		}

		GLint previousVertexArray = 0;
		GLint previousArrayBuffer = 0;
		glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVertexArray);
		glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousArrayBuffer);
		glBindVertexArray(vertexArray_);
		glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
		auto attribute = [](GLint location, GLint size, GLenum type, GLboolean normalized,
			std::size_t offset)
		{
			glEnableVertexAttribArray(static_cast<GLuint>(location));
			glVertexAttribPointer(static_cast<GLuint>(location), size, type, normalized,
				sizeof(ProjectedPrimitiveVertex), reinterpret_cast<const void *>(offset));
		};
		attribute(positionAttribute_, 3, GL_FLOAT, GL_FALSE, offsetof(ProjectedPrimitiveVertex, position));
		attribute(rhwAttribute_, 1, GL_FLOAT, GL_FALSE, offsetof(ProjectedPrimitiveVertex, rhw));
		attribute(diffuseAttribute_, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(ProjectedPrimitiveVertex, diffuse));
		attribute(specularAttribute_, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(ProjectedPrimitiveVertex, specular));
		attribute(fogColorAttribute_, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(ProjectedPrimitiveVertex, fogColor));
		attribute(fogAmountAttribute_, 1, GL_FLOAT, GL_FALSE, offsetof(ProjectedPrimitiveVertex, fogAmount));
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			attribute(uvAttributes_[stage], 2, GL_FLOAT, GL_FALSE,
				offsetof(ProjectedPrimitiveVertex, uv) + stage * sizeof(float) * 2);
		glBindVertexArray(static_cast<GLuint>(previousVertexArray));
		glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousArrayBuffer));
		return true;
	}

	void OpenGLProjectedPrimitiveRenderer::Shutdown()
	{
		for(auto &entry : visibilityQueries_)
			if(entry.second.object)
				glDeleteQueries(1, &entry.second.object);
		visibilityQueries_.clear();
		frameIndex_ = 0;
		issuedVisibilityQueries_ = 0;
		for(auto &filters : samplers_)
			for(auto &addressRows : filters)
				for(GLuint &sampler : addressRows)
				{
					if(sampler) glDeleteSamplers(1, &sampler);
					sampler = 0;
				}
		if(vertexArray_) glDeleteVertexArrays(1, &vertexArray_);
		if(vertexBuffer_) glDeleteBuffers(1, &vertexBuffer_);
		if(program_) glDeleteProgram(program_);
		vertexArray_ = 0;
		vertexBuffer_ = 0;
		program_ = 0;
	}

	void OpenGLProjectedPrimitiveRenderer::BeginFrame(std::uint64_t frameIndex)
	{
		frameIndex_ = frameIndex;
		issuedVisibilityQueries_ = 0;
		constexpr std::uint64_t kQueryLifetimeFrames = 300;
		for(auto it = visibilityQueries_.begin(); it != visibilityQueries_.end();)
		{
			if(it->second.lastUsedFrame + kQueryLifetimeFrames >= frameIndex_)
			{
				it->second.scheduled = false;
				++it;
				continue;
			}
			if(it->second.object)
				glDeleteQueries(1, &it->second.object);
			it = visibilityQueries_.erase(it);
		}
	}

	DepthVisibilityRequest OpenGLProjectedPrimitiveRenderer::PrepareDepthVisibility(
		OpenGLRenderBackend *, std::uint64_t key)
	{
		if(!program_)
			return {};
		VisibilityQuery &query = visibilityQueries_[key];
		query.lastUsedFrame = frameIndex_;
		if(!query.object)
		{
			glGenQueries(1, &query.object);
			if(!query.object)
				return {};
		}

		// Never wait, and never consume a query issued earlier in this same frame.
		// Consuming a just-issued result must not depend on segment flush timing.
		if(query.pending && query.lastIssuedFrame != frameIndex_)
		{
			GLuint available = GL_FALSE;
			glGetQueryObjectuiv(query.object, GL_QUERY_RESULT_AVAILABLE, &available);
			if(available == GL_TRUE)
			{
				GLuint samplesPassed = 0;
				glGetQueryObjectuiv(query.object, GL_QUERY_RESULT, &samplesPassed);
				query.coverage = std::clamp(
					static_cast<float>(samplesPassed) / query.normalizationSamples, 0.0f, 1.0f);
				query.pending = false;
			}
		}

		constexpr std::uint64_t kQueryCadence = 4;
		const std::uint64_t querySlot = (key >> 4u) & (kQueryCadence - 1u);
		const bool issue = !query.pending && !query.scheduled &&
			(!query.hasIssued || (query.lastIssuedFrame != frameIndex_ &&
				(frameIndex_ & (kQueryCadence - 1u)) == querySlot));
		if(issue)
			query.scheduled = true;
		return {query.coverage, issue};
	}

	void OpenGLProjectedPrimitiveRenderer::IssueDepthVisibility(
		OpenGLRenderBackend *context, const DepthVisibilityProbe &probe)
	{
		const auto found = visibilityQueries_.find(probe.key);
		if(found == visibilityQueries_.end() || !found->second.scheduled || found->second.pending)
			return;
		VisibilityQuery &query = found->second;
		query.scheduled = false;
		if(!program_ || !probe.Valid())
			return;
		const auto vertices = probe.Vertices();
		ProjectedPrimitiveState state = {};
		state.cullMode = CullMode::None;
		glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
		glBeginQuery(GL_SAMPLES_PASSED, query.object);
		Draw(context, vertices.data(), vertices.size(), nullptr, state, UiBlendMode::Opaque,
			UiDepthMode::Read, 0.0f, probe.width, probe.height);
		glEndQuery(GL_SAMPLES_PASSED);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		query.normalizationSamples = probe.expectedSamples;
		query.pending = true;
		query.hasIssued = true;
		query.lastIssuedFrame = frameIndex_;
		++issuedVisibilityQueries_;
	}

	void OpenGLProjectedPrimitiveRenderer::Draw(OpenGLRenderBackend *context,
		const ProjectedPrimitiveVertex *vertices, std::size_t count,
		const UiTexture *const *textures, const ProjectedPrimitiveState &state,
		UiBlendMode blendMode, UiDepthMode depthMode, float alphaRef, int width, int height)
	{
		if(!program_ || !vertexArray_ || !vertexBuffer_ || !vertices || count == 0 || count % 3 != 0 || width <= 0 || height <= 0)
			return;
		glViewport(0, 0, width, height);
		if(depthMode == UiDepthMode::Off)
		{
			glDisable(GL_DEPTH_TEST);
			glDepthMask(GL_FALSE);
		}
		else
		{
			glEnable(GL_DEPTH_TEST);
			glDepthFunc(GL_LEQUAL);
			glDepthMask(depthMode == UiDepthMode::ReadWrite ? GL_TRUE : GL_FALSE);
		}
		glFrontFace(GL_CCW);
		glCullFace(GL_BACK);
		if(state.cullMode == CullMode::None)
			glDisable(GL_CULL_FACE);
		else
			glEnable(GL_CULL_FACE);
		SetBlendMode(blendMode);
		glUseProgram(program_);

		const float w = static_cast<float>(width);
		const float h = static_cast<float>(height);
		const float ortho[16] = {
			2.0f / w, 0.0f, 0.0f, 0.0f,
			0.0f, -2.0f / h, 0.0f, 0.0f,
			0.0f, 0.0f, 2.0f, 0.0f,
			-1.0f, 1.0f, -1.0f, 1.0f};
		glUniformMatrix4fv(orthoUniform_, 1, GL_FALSE, ortho);
		glUniform4f(textureFactorUniform_,
			state.textureFactor[0], state.textureFactor[1],
			state.textureFactor[2], state.textureFactor[3]);
		glUniform1f(alphaRefUniform_, std::clamp(alphaRef, 0.0f, 1.0f));

		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			const ProjectedTextureStage &stageState = state.textureStages[stage];
			const GLuint texture = textures && textures[stage] ? textures[stage]->texture : 0;
			glActiveTexture(GL_TEXTURE0 + stage);
			glBindTexture(GL_TEXTURE_2D, texture);
			glBindSampler(stage, samplers_[static_cast<int>(stageState.sampling)]
				[static_cast<int>(stageState.addressU)][static_cast<int>(stageState.addressV)]);
			glUniform1i(textureUniforms_[stage], static_cast<GLint>(stage));
			glUniform4f(colorStateUniforms_[stage], static_cast<float>(stageState.colorOperation),
				EncodeArgument(stageState.colorArgument1), EncodeArgument(stageState.colorArgument2),
				stageState.enabled ? 1.0f : 0.0f);
			glUniform4f(alphaStateUniforms_[stage], static_cast<float>(stageState.alphaOperation),
				EncodeArgument(stageState.alphaArgument1), EncodeArgument(stageState.alphaArgument2),
				texture ? 1.0f : 0.0f);
		}

		glBindVertexArray(vertexArray_);
		glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
		glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(count * sizeof(ProjectedPrimitiveVertex)),
			vertices, GL_STREAM_DRAW);

		glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(count));
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			glBindSampler(stage, 0);
		}
		glActiveTexture(GL_TEXTURE0);
		glBindVertexArray(context ? context->DefaultVertexArray() : 0);
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		glUseProgram(0);
		glDepthMask(GL_TRUE);
		glEnable(GL_DEPTH_TEST);
		glDisable(GL_CULL_FACE);
	}
}
}
