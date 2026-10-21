#include "render/backends/opengl/OpenGLUiRenderer.h"
#include "render/CompiledShaders.h"
#include "render/shared/PrimitiveGeometry.h"

#include <algorithm>
#include <cstring>
#include <stddef.h>
#include <string.h>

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
	}

	OpenGLUiRenderer::OpenGLUiRenderer() :
		program_(0), vertexArray_(0), vertexBuffer_(0), constantBuffer_(0), active_(false),
		batchTexture_(0), batchHasTexture_(false), blendMode_(UiBlendMode::Alpha),
		depthMode_(UiDepthMode::Off), alphaRef_(0.0f), samplingMode_(UiSamplingMode::Point),
		addressU_(UiAddressMode::Clamp), addressV_(UiAddressMode::Clamp),
		width_(0), height_(0)
	{
		memset(samplers_, 0, sizeof(samplers_));
	}

	OpenGLUiRenderer::~OpenGLUiRenderer()
	{
		Shutdown();
	}

	bool OpenGLUiRenderer::Initialize(OpenGLRenderBackend *)
	{
		Shutdown();

		program_ = LinkOpenGLProgram(CompiledShaders::UiVertex, CompiledShaders::UiFragment, "UI");
		if(!program_ || !CheckOpenGLUniformBlock(program_, "UI", "UiConstants", sizeof(UiShaderConstants)))
		{
			Shutdown();
			return false;
		}

		glGenVertexArrays(1, &vertexArray_);
		glGenBuffers(1, &vertexBuffer_);
		glGenBuffers(1, &constantBuffer_);
		if(!vertexArray_ || !vertexBuffer_ || !constantBuffer_)
		{
			Shutdown();
			return false;
		}
		// The attribute layout belongs to this VAO and this buffer object.
		// Replacing its storage in Flush does not invalidate the VAO bindings.
		GLint previousArray = 0, previousBuffer = 0;
		glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousArray);
		glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
		glBindVertexArray(vertexArray_);
		glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
		// Locations of ui.vert.
		for(GLuint attribute = 0; attribute < 7; ++attribute)
			glEnableVertexAttribArray(attribute);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(UiSpriteVertex), (const void *)offsetof(UiSpriteVertex, position));
		glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(UiSpriteVertex), (const void *)offsetof(UiSpriteVertex, uv));
		glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(UiSpriteVertex), (const void *)offsetof(UiSpriteVertex, color));
		glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(UiSpriteVertex), (const void *)offsetof(UiSpriteVertex, specular));
		glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(UiSpriteVertex), (const void *)offsetof(UiSpriteVertex, fogColor));
		glVertexAttribPointer(5, 1, GL_FLOAT, GL_FALSE, sizeof(UiSpriteVertex), (const void *)offsetof(UiSpriteVertex, fogAmount));
		glVertexAttribPointer(6, 1, GL_FLOAT, GL_FALSE, sizeof(UiSpriteVertex), (const void *)offsetof(UiSpriteVertex, rhw));

		glBindVertexArray(static_cast<GLuint>(previousArray));
		glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousBuffer));
		for(int filter = 0; filter < 2; ++filter)
		{
			for(int addressU = 0; addressU < 3; ++addressU)
			{
				for(int addressV = 0; addressV < 3; ++addressV)
				{
					GLuint &sampler = samplers_[filter][addressU][addressV];
					glGenSamplers(1, &sampler);
					if(!sampler)
					{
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
			}
		}
		glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, sizeof(UiShaderConstants), nullptr, GL_STREAM_DRAW);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		vertices_.reserve(4096);
		return true;
	}

	void OpenGLUiRenderer::Shutdown()
	{
		for(auto &filters : samplers_)
			for(auto &addressRows : filters)
				for(GLuint &sampler : addressRows)
				{
					if(sampler) glDeleteSamplers(1, &sampler);
					sampler = 0;
				}
		if(vertexBuffer_)
		{
			glDeleteBuffers(1, &vertexBuffer_);
			vertexBuffer_ = 0;
			vertexRing_.Reset();
		}
		if(vertexArray_)
		{
			glDeleteVertexArrays(1, &vertexArray_);
			vertexArray_ = 0;
		}
		if(constantBuffer_)
		{
			glDeleteBuffers(1, &constantBuffer_);
			constantBuffer_ = 0;
		}
		constantCache_.Invalidate();
		if(program_)
		{
			glDeleteProgram(program_);
			program_ = 0;
		}
		active_ = false;
		vertices_.clear();
	}

	void OpenGLUiRenderer::Begin(OpenGLRenderBackend *, int width, int height, bool linearOutput)
	{
		if(!program_ || width <= 0 || height <= 0)
			return;
		active_ = true;
		width_ = width;
		height_ = height;
		vertices_.clear();
		batchTexture_ = 0;
		batchHasTexture_ = false;
		blendMode_ = UiBlendMode::Alpha;
		depthMode_ = UiDepthMode::Off;
		alphaRef_ = 0.0f;
		samplingMode_ = UiSamplingMode::Point;
		addressU_ = UiAddressMode::Clamp;
		addressV_ = UiAddressMode::Clamp;

		glViewport(0, 0, width, height);
		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glDisable(GL_CULL_FACE);

		glUseProgram(program_);

		// Pixel->NDC ortho, column-major (matrix * vector), top-left origin and
		// Direct3D [0, 1] clip depth; the compiled shader converts it for OpenGL.
		float w = (float)width;
		float h = (float)height;
		float ortho[16] = {
			2.0f / w, 0.0f,      0.0f, 0.0f,
			0.0f,     -2.0f / h, 0.0f, 0.0f,
			0.0f,     0.0f,      1.0f, 0.0f,
			-1.0f,    1.0f,      0.0f, 1.0f
		};
		std::memcpy(constants_.ortho, ortho, sizeof(ortho));
		constants_.alphaRef = 0.0f;
		constants_.outputLinear = linearOutput ? 1.0f : 0.0f;
		glBindBufferBase(GL_UNIFORM_BUFFER, 0, constantBuffer_);
		glBindSampler(0, samplers_[static_cast<int>(samplingMode_)]
			[static_cast<int>(addressU_)][static_cast<int>(addressV_)]);
	}

	void OpenGLUiRenderer::SetDepthMode(UiDepthMode mode)
	{
		if(!active_ || mode == depthMode_)
			return;
		Flush();
		depthMode_ = mode;
		if(mode == UiDepthMode::Off)
		{
			glDisable(GL_DEPTH_TEST);
			glDepthMask(GL_FALSE);
		}
		else
		{
			glEnable(GL_DEPTH_TEST);
			glDepthFunc(GL_LEQUAL);
			glDepthMask(mode == UiDepthMode::ReadWrite ? GL_TRUE : GL_FALSE);
		}
	}

	void OpenGLUiRenderer::SetAlphaRef(float alphaRef)
	{
		if(!active_)
			return;
		alphaRef = alphaRef < 0.0f ? 0.0f : (alphaRef > 1.0f ? 1.0f : alphaRef);
		if(alphaRef == alphaRef_)
			return;
		Flush();
		alphaRef_ = alphaRef;
		constants_.alphaRef = alphaRef_;
	}

	void OpenGLUiRenderer::SetSamplingMode(UiSamplingMode mode)
	{
		if(!active_ || mode == samplingMode_)
			return;
		Flush();
		samplingMode_ = mode;
		glBindSampler(0, samplers_[static_cast<int>(samplingMode_)]
			[static_cast<int>(addressU_)][static_cast<int>(addressV_)]);
	}

	void OpenGLUiRenderer::SetAddressMode(UiAddressMode addressU, UiAddressMode addressV)
	{
		if(!active_ || (addressU == addressU_ && addressV == addressV_))
			return;
		Flush();
		addressU_ = addressU;
		addressV_ = addressV;
		glBindSampler(0, samplers_[static_cast<int>(samplingMode_)]
			[static_cast<int>(addressU_)][static_cast<int>(addressV_)]);
	}

	void OpenGLUiRenderer::SetBlendMode(UiBlendMode mode)
	{
		if(!active_ || mode == blendMode_)
			return;
		Flush();
		blendMode_ = mode;
		switch(mode)
		{
		case UiBlendMode::Opaque:
			glDisable(GL_BLEND);
			glBlendFunc(GL_ONE, GL_ZERO);
			break;
		case UiBlendMode::Color:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR);
			break;
		case UiBlendMode::Shadow:
			glEnable(GL_BLEND);
			glBlendFunc(GL_ZERO, GL_SRC_COLOR);
			break;
		case UiBlendMode::Lamp:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			break;
		case UiBlendMode::AddColor:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_COLOR, GL_ONE);
			break;
		case UiBlendMode::InverseShadow:
			glEnable(GL_BLEND);
			glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR);
			break;
		case UiBlendMode::Alpha:
		default:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			break;
		}
	}

	void OpenGLUiRenderer::Flush()
	{
		if(vertices_.empty())
			return;

		glBindVertexArray(vertexArray_);
		glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
		constants_.useTexture = batchHasTexture_ ? 1.0f : 0.0f;
		UploadConstants();
		glBindBufferBase(GL_UNIFORM_BUFFER, 0, constantBuffer_);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, batchHasTexture_ ? batchTexture_ : 0);

		constexpr GLbitfield append = GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_RANGE_BIT | GL_MAP_UNSYNCHRONIZED_BIT;
		for(std::size_t first = 0; first < vertices_.size();)
		{
			const std::size_t chunk = std::min(vertexRing_.Capacity(), vertices_.size() - first);
			const auto range = vertexRing_.Allocate(chunk);
			if(range.replace)
				glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertexRing_.Capacity() * sizeof(UiSpriteVertex)),
					nullptr, GL_STREAM_DRAW);
			void *target = glMapBufferRange(GL_ARRAY_BUFFER, static_cast<GLintptr>(range.first * sizeof(UiSpriteVertex)),
				static_cast<GLsizeiptr>(chunk * sizeof(UiSpriteVertex)), append);
			if(target)
				std::memcpy(target, vertices_.data() + first, chunk * sizeof(UiSpriteVertex));
			if(!target || glUnmapBuffer(GL_ARRAY_BUFFER) != GL_TRUE)
			{
				vertexRing_.Reset();
				break;
			}
			glDrawArrays(GL_TRIANGLES, static_cast<GLint>(range.first), static_cast<GLsizei>(chunk));
			statistics_.Upload(chunk, sizeof(UiSpriteVertex));
			statistics_.Draw(chunk);
			first += chunk;
		}

		glBindBuffer(GL_ARRAY_BUFFER, 0);

		vertices_.clear();
	}

	void OpenGLUiRenderer::UploadConstants()
	{
		if(constantCache_.Matches(constants_))
			return;
		glBindBuffer(GL_UNIFORM_BUFFER, constantBuffer_);
		glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(UiShaderConstants), &constants_);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		constantCache_.Commit(constants_);
	}

	void OpenGLUiRenderer::DrawQuad(const UiRect &dst, float u0, float v0, float u1, float v1, unsigned int rgba, const UiTexture *texture, float additive)
	{
		if(!active_)
			return;
		GLuint tex = (texture && texture->texture) ? texture->texture : 0;
		bool hasTex = tex != 0;
		if(!vertices_.empty() && (hasTex != batchHasTexture_ || (hasTex && tex != batchTexture_)))
			Flush();
		if(vertices_.empty())
		{
			batchTexture_ = tex;
			batchHasTexture_ = hasTex;
		}

        AppendUiQuad(vertices_, dst, u0, v0, u1, v1, rgba, additive);
    }

	void OpenGLUiRenderer::DrawTriangles(const UiSpriteVertex *vertices, size_t count, const UiTexture *texture)
	{
		if(!active_ || !vertices || count == 0 || count % 3 != 0)
			return;
		const GLuint tex = texture && texture->texture ? texture->texture : 0;
		const bool hasTex = tex != 0;
		if(!vertices_.empty() && (hasTex != batchHasTexture_ || (hasTex && tex != batchTexture_)))
			Flush();
		if(vertices_.empty())
		{
			batchTexture_ = tex;
			batchHasTexture_ = hasTex;
		}
		vertices_.insert(vertices_.end(), vertices, vertices + count);
	}

	void OpenGLUiRenderer::End(OpenGLRenderBackend *context)
	{
		if(!active_)
			return;
		Flush();
		glBindSampler(0, 0);
		glUseProgram(0);
		glBindVertexArray(context ? context->DefaultVertexArray() : 0);
		glDepthMask(GL_TRUE);
		glEnable(GL_DEPTH_TEST);
		active_ = false;
	}
}
}
