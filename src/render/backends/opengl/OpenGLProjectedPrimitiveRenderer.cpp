#include "render/backends/opengl/OpenGLProjectedPrimitiveRenderer.h"
#include "render/CompiledShaders.h"
#include "render/shared/PrimitiveGeometry.h"
#include "render/shared/ProjectedMaterial.h"
#include <string>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>

#include "core/diagnostics/Log.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLShaders.h"

namespace Priston
{
namespace Render
{
	namespace
	{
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

	}

	OpenGLProjectedPrimitiveRenderer::OpenGLProjectedPrimitiveRenderer() = default;

	OpenGLProjectedPrimitiveRenderer::~OpenGLProjectedPrimitiveRenderer()
	{
		Shutdown();
	}

	bool OpenGLProjectedPrimitiveRenderer::Initialize(OpenGLRenderBackend *device)
	{
		if(!device)
			return false;
		Shutdown();
		program_ = LinkOpenGLProgram(CompiledShaders::ProjectedVertex, CompiledShaders::ProjectedFragment,
			"projected primitive");
		if(!program_ || !CheckOpenGLUniformBlock(program_, "projected primitive", "ProjectedConstants",
			sizeof(ProjectedShaderConstants)))
		{
			Shutdown();
			return false;
		}
		glGenBuffers(1, &constantBuffer_);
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
		if(!vertexArray_ || !vertexBuffer_ || !constantBuffer_)
		{
			Shutdown();
			return false;
		}
		glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, sizeof(ProjectedShaderConstants), nullptr, GL_STREAM_DRAW);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);

		GLint previousVertexArray = 0;
		GLint previousArrayBuffer = 0;
		glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVertexArray);
		glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousArrayBuffer);
		glBindVertexArray(vertexArray_);
		glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
		// Locations of projected.vert.
		auto attribute = [](GLuint location, GLint size, GLenum type, GLboolean normalized,
			std::size_t offset)
		{
			glEnableVertexAttribArray(location);
			glVertexAttribPointer(location, size, type, normalized,
				sizeof(ProjectedPrimitiveVertex), reinterpret_cast<const void *>(offset));
		};
		attribute(0, 3, GL_FLOAT, GL_FALSE, offsetof(ProjectedPrimitiveVertex, position));
		attribute(1, 1, GL_FLOAT, GL_FALSE, offsetof(ProjectedPrimitiveVertex, rhw));
		attribute(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(ProjectedPrimitiveVertex, diffuse));
		attribute(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(ProjectedPrimitiveVertex, specular));
		attribute(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(ProjectedPrimitiveVertex, fogColor));
		attribute(5, 1, GL_FLOAT, GL_FALSE, offsetof(ProjectedPrimitiveVertex, fogAmount));
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			attribute(6 + stage, 2, GL_FLOAT, GL_FALSE,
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
		if(constantBuffer_) glDeleteBuffers(1, &constantBuffer_);
		vertexArray_ = 0;
		vertexBuffer_ = 0;
		program_ = 0;
		constantBuffer_ = 0;
		bindings_ = {};
		constantCache_.Invalidate();
		vertexRing_.Reset();
	}

	void OpenGLProjectedPrimitiveRenderer::BeginFrame(std::uint64_t frameIndex)
	{
		frameIndex_ = frameIndex;
		issuedVisibilityQueries_ = 0;
        AdvanceVisibilityQueries(visibilityQueries_, frameIndex_, [](auto &object) {
            if (object)
                glDeleteQueries(1, &object);
        });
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

        return query.Schedule(key, frameIndex_);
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
        query.Issued(frameIndex_, probe.expectedSamples);
        ++issuedVisibilityQueries_;
	}

	void OpenGLProjectedPrimitiveRenderer::Release(OpenGLRenderBackend *context)
	{
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			glBindSampler(stage, 0);
		glActiveTexture(GL_TEXTURE0);
		glBindVertexArray(context ? context->DefaultVertexArray() : 0);
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		glUseProgram(0);
		glDepthMask(GL_TRUE);
		glEnable(GL_DEPTH_TEST);
		glDisable(GL_CULL_FACE);
	}

	void OpenGLProjectedPrimitiveRenderer::EndPass(OpenGLRenderBackend *context)
	{
		if(bindings_.EndPass())
			Release(context);
	}

	void OpenGLProjectedPrimitiveRenderer::Draw(OpenGLRenderBackend *context,
		const ProjectedPrimitiveVertex *vertices, std::size_t count,
		const UiTexture *const *textures, const ProjectedPrimitiveState &state,
		UiBlendMode blendMode, UiDepthMode depthMode, float alphaRef, int width, int height)
	{
		if(!program_ || !vertexArray_ || !vertexBuffer_ || !vertices || count == 0 || count % 3 != 0 || width <= 0 || height <= 0)
			return;
		bindings_.BeginDraw();
		if(bindings_.BindShared())
		{
			glUseProgram(program_);
			glBindVertexArray(vertexArray_);
			glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
			glFrontFace(GL_CCW);
			glCullFace(GL_BACK);
		}
		if(bindings_.BindViewport(width, height))
			glViewport(0, 0, width, height);
		if(bindings_.BindDepth(depthMode))
		{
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
		}
		if(bindings_.BindCull(state.cullMode))
		{
			if(state.cullMode == CullMode::None)
				glDisable(GL_CULL_FACE);
			else
				glEnable(GL_CULL_FACE);
		}
		if(bindings_.BindBlend(blendMode, true))
			SetBlendMode(blendMode);

		ProjectedShaderConstants constants = {};
		const float w = static_cast<float>(width);
		const float h = static_cast<float>(height);
		constants.ortho[0] = 2.0f / w; constants.ortho[5] = -2.0f / h; constants.ortho[10] = 1.0f;
		constants.ortho[12] = -1.0f; constants.ortho[13] = 1.0f; constants.ortho[15] = 1.0f;
		bool hasTexture[kMaxMaterialTextureStages] = {};
		for(unsigned stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			hasTexture[stage] = textures && textures[stage] && textures[stage]->texture;
		constants.material = BuildProjectedMaterialConstants(state, hasTexture, alphaRef);
		constants.material.outputLinear = sceneLinear_ ? 1.0f : 0.0f;
		if(!constantCache_.Matches(constants))
		{
			glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
			glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(constants), &constants);
			glBindBuffer(GL_UNIFORM_BUFFER, 0);
			constantCache_.Commit(constants);
		}
		glBindBufferBase(GL_UNIFORM_BUFFER, 0, constantBuffer_);

		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			const ProjectedTextureStage &stageState = state.textureStages[stage];
			const GLuint texture = textures && textures[stage] ? textures[stage]->texture : 0;
			const GLuint sampler = samplers_[static_cast<int>(stageState.sampling)]
				[static_cast<int>(stageState.addressU)][static_cast<int>(stageState.addressV)];
			if(bindings_.BindTexture(stage, texture))
			{
				glActiveTexture(GL_TEXTURE0 + stage);
				glBindTexture(GL_TEXTURE_2D, texture);
			}
			if(bindings_.BindSampler(stage, sampler))
				glBindSampler(stage, sampler);
		}

		constexpr GLbitfield append = GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_RANGE_BIT | GL_MAP_UNSYNCHRONIZED_BIT;
		for(std::size_t first = 0; first < count;)
		{
			const std::size_t chunk = std::min(vertexRing_.Capacity(), count - first);
			const auto range = vertexRing_.Allocate(chunk);
			if(range.replace)
				glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertexRing_.Capacity() * sizeof(ProjectedPrimitiveVertex)),
					nullptr, GL_STREAM_DRAW);
			void *target = glMapBufferRange(GL_ARRAY_BUFFER,
				static_cast<GLintptr>(range.first * sizeof(ProjectedPrimitiveVertex)),
				static_cast<GLsizeiptr>(chunk * sizeof(ProjectedPrimitiveVertex)), append);
			if(target)
				std::memcpy(target, vertices + first, chunk * sizeof(ProjectedPrimitiveVertex));
			if(!target || glUnmapBuffer(GL_ARRAY_BUFFER) != GL_TRUE)
			{
				Log::getInstance()->output(LOG_ERROR, "OpenGL projected vertex upload failed");
				vertexRing_.Reset();
				break;
			}
			glDrawArrays(GL_TRIANGLES, static_cast<GLint>(range.first), static_cast<GLsizei>(chunk));
			statistics_.Upload(chunk, sizeof(ProjectedPrimitiveVertex));
			statistics_.Draw(chunk);
			first += chunk;
		}
		if(!bindings_.InPass())
			Release(context);
	}
}
}
