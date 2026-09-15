#include "Render/opengl/OpenGLUiRenderer.h"

#include <stddef.h>
#include <string.h>

#include "Log/Log.h"
#include "Render/opengl/OpenGLRenderBackend.h"

namespace Priston
{
namespace Render
{
	namespace
	{
		const char *kUiVertexShader =
			"#version 330 core\n"
			"in vec3 aPosition;\n"
			"in vec2 aTexCoord;\n"
			"in vec4 aColor;\n"
			"in vec4 aSpecular;\n"
			"in vec4 aFogColor;\n"
			"in float aFogAmount;\n"
			"in float aRhw;\n"
			"uniform mat4 uOrtho;\n"
			"out vec2 vTexCoord;\n"
			"out vec4 vColor;\n"
			"out vec4 vSpecular;\n"
			"out vec4 vFogColor;\n"
			"out float vFogAmount;\n"
			"void main()\n"
			"{\n"
			"    vec4 projected = uOrtho * vec4(aPosition, 1.0);\n"
			"    float clipW = aRhw > 0.0000001 ? 1.0 / aRhw : 1.0;\n"
			"    gl_Position = vec4(projected.xyz * clipW, clipW);\n"
			"    vTexCoord = aTexCoord;\n"
			"    vColor = aColor;\n"
			"    vSpecular = aSpecular;\n"
			"    vFogColor = aFogColor;\n"
			"    vFogAmount = aFogAmount;\n"
			"}\n";

		const char *kUiFragmentShader =
			"#version 330 core\n"
            "out vec4 fragmentColor;\n"
			"uniform sampler2D uTexture;\n"
			"uniform float uUseTexture;\n"
			"uniform float uAlphaRef;\n"
			"in vec2 vTexCoord;\n"
			"in vec4 vColor;\n"
			"in vec4 vSpecular;\n"
			"in vec4 vFogColor;\n"
			"in float vFogAmount;\n"
			"void main()\n"
			"{\n"
			"    vec4 color = vColor;\n"
			"    if(uUseTexture > 0.5)\n"
			"        color *= texture(uTexture, vTexCoord);\n"
			"    color.rgb = clamp(color.rgb + vSpecular.rgb, 0.0, 1.0);\n"
			"    if(color.a < uAlphaRef) discard;\n"
			"    color.rgb = mix(color.rgb, vFogColor.rgb, clamp(vFogAmount, 0.0, 1.0));\n"
			"    fragmentColor = color;\n"
			"}\n";

		GLuint CompileShader(GLenum type, const char *source, const char *label)
		{
			GLuint shader = glCreateShader(type);
			if(!shader)
				return 0;
			glShaderSource(shader, 1, &source, 0);
			glCompileShader(shader);
			GLint ok = GL_FALSE;
			glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
			if(ok != GL_TRUE)
			{
				char log[1024] = {};
				glGetShaderInfoLog(shader, sizeof(log), 0, log);
				Log::getInstance()->output(LOG_ERROR, "OpenGL UI %s shader compile failed: %s", label, log);
				glDeleteShader(shader);
				return 0;
			}
			return shader;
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
	}

	OpenGLUiRenderer::OpenGLUiRenderer() :
		program_(0), vertexArray_(0), vertexBuffer_(0), positionAttribute_(-1), texCoordAttribute_(-1), colorAttribute_(-1),
		specularAttribute_(-1), fogColorAttribute_(-1), fogAmountAttribute_(-1), rhwAttribute_(-1),
		orthoUniform_(-1), useTextureUniform_(-1), textureUniform_(-1),
		alphaRefUniform_(-1), active_(false),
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

		GLuint vs = CompileShader(GL_VERTEX_SHADER, kUiVertexShader, "vertex");
		GLuint fs = CompileShader(GL_FRAGMENT_SHADER, kUiFragmentShader, "fragment");
		if(!vs || !fs)
		{
			if(vs) glDeleteShader(vs);
			if(fs) glDeleteShader(fs);
			return false;
		}

		program_ = glCreateProgram();
		glAttachShader(program_, vs);
		glAttachShader(program_, fs);
		glBindAttribLocation(program_, 0, "aPosition");
		glBindAttribLocation(program_, 1, "aTexCoord");
		glBindAttribLocation(program_, 2, "aColor");
		glBindAttribLocation(program_, 3, "aSpecular");
		glBindAttribLocation(program_, 4, "aFogColor");
		glBindAttribLocation(program_, 5, "aFogAmount");
		glBindAttribLocation(program_, 6, "aRhw");
		glLinkProgram(program_);
		glDeleteShader(vs);
		glDeleteShader(fs);

		GLint linked = GL_FALSE;
		glGetProgramiv(program_, GL_LINK_STATUS, &linked);
		if(linked != GL_TRUE)
		{
			char log[1024] = {};
			glGetProgramInfoLog(program_, sizeof(log), 0, log);
			Log::getInstance()->output(LOG_ERROR, "OpenGL UI shader link failed: %s", log);
			glDeleteProgram(program_);
			program_ = 0;
			return false;
		}

		positionAttribute_ = glGetAttribLocation(program_, "aPosition");
		texCoordAttribute_ = glGetAttribLocation(program_, "aTexCoord");
		colorAttribute_ = glGetAttribLocation(program_, "aColor");
		specularAttribute_ = glGetAttribLocation(program_, "aSpecular");
		fogColorAttribute_ = glGetAttribLocation(program_, "aFogColor");
		fogAmountAttribute_ = glGetAttribLocation(program_, "aFogAmount");
		rhwAttribute_ = glGetAttribLocation(program_, "aRhw");
		orthoUniform_ = glGetUniformLocation(program_, "uOrtho");
		useTextureUniform_ = glGetUniformLocation(program_, "uUseTexture");
		textureUniform_ = glGetUniformLocation(program_, "uTexture");
		alphaRefUniform_ = glGetUniformLocation(program_, "uAlphaRef");
		if(positionAttribute_ < 0 || texCoordAttribute_ < 0 || colorAttribute_ < 0 ||
			specularAttribute_ < 0 || fogColorAttribute_ < 0 || fogAmountAttribute_ < 0 || rhwAttribute_ < 0 ||
			orthoUniform_ < 0 || useTextureUniform_ < 0 ||
			textureUniform_ < 0 || alphaRefUniform_ < 0)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL UI shader interface is incomplete (position=%d uv=%d color=%d specular=%d fogColor=%d fogAmount=%d ortho=%d useTexture=%d texture=%d alphaRef=%d)",
				positionAttribute_, texCoordAttribute_, colorAttribute_, specularAttribute_, fogColorAttribute_, fogAmountAttribute_,
				orthoUniform_, useTextureUniform_, textureUniform_, alphaRefUniform_);
			Shutdown();
			return false;
		}

		glGenVertexArrays(1, &vertexArray_);
		glGenBuffers(1, &vertexBuffer_);
		if(!vertexArray_ || !vertexBuffer_)
		{
			Shutdown();
			return false;
		}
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
		}
		if(vertexArray_)
		{
			glDeleteVertexArrays(1, &vertexArray_);
			vertexArray_ = 0;
		}
		if(program_)
		{
			glDeleteProgram(program_);
			program_ = 0;
		}
		active_ = false;
		vertices_.clear();
		positionAttribute_ = -1;
		texCoordAttribute_ = -1;
		colorAttribute_ = -1;
		specularAttribute_ = -1;
		fogColorAttribute_ = -1;
		fogAmountAttribute_ = -1;
		rhwAttribute_ = -1;
		orthoUniform_ = -1;
		useTextureUniform_ = -1;
		textureUniform_ = -1;
		alphaRefUniform_ = -1;
	}

	void OpenGLUiRenderer::Begin(OpenGLRenderBackend *, int width, int height)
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

		// Pixel->NDC ortho, column-major (matrix * vector), top-left origin.
		float w = (float)width;
		float h = (float)height;
		float ortho[16] = {
			2.0f / w, 0.0f,      0.0f, 0.0f,
			0.0f,     -2.0f / h, 0.0f, 0.0f,
			0.0f,     0.0f,      2.0f, 0.0f,
			-1.0f,    1.0f,     -1.0f, 1.0f
		};
		glUniformMatrix4fv(orthoUniform_, 1, GL_FALSE, ortho);
		glUniform1i(textureUniform_, 0);
		glUniform1f(alphaRefUniform_, 0.0f);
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
		glUniform1f(alphaRefUniform_, alphaRef_);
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
		glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vertices_.size() * sizeof(UiSpriteVertex)), vertices_.data(), GL_STREAM_DRAW);

		glEnableVertexAttribArray((GLuint)positionAttribute_);
		glEnableVertexAttribArray((GLuint)texCoordAttribute_);
		glEnableVertexAttribArray((GLuint)colorAttribute_);
		glEnableVertexAttribArray((GLuint)specularAttribute_);
		glEnableVertexAttribArray((GLuint)fogColorAttribute_);
		glEnableVertexAttribArray((GLuint)fogAmountAttribute_);
		glEnableVertexAttribArray((GLuint)rhwAttribute_);
		glVertexAttribPointer((GLuint)specularAttribute_, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(UiSpriteVertex), (const void *)offsetof(UiSpriteVertex, specular));
		glVertexAttribPointer((GLuint)positionAttribute_, 3, GL_FLOAT, GL_FALSE, sizeof(UiSpriteVertex), (const void *)offsetof(UiSpriteVertex, position));
		glVertexAttribPointer((GLuint)texCoordAttribute_, 2, GL_FLOAT, GL_FALSE, sizeof(UiSpriteVertex), (const void *)offsetof(UiSpriteVertex, uv));
		glVertexAttribPointer((GLuint)colorAttribute_, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(UiSpriteVertex), (const void *)offsetof(UiSpriteVertex, color));
		glVertexAttribPointer((GLuint)fogColorAttribute_, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(UiSpriteVertex), (const void *)offsetof(UiSpriteVertex, fogColor));
		glVertexAttribPointer((GLuint)fogAmountAttribute_, 1, GL_FLOAT, GL_FALSE, sizeof(UiSpriteVertex), (const void *)offsetof(UiSpriteVertex, fogAmount));
		glVertexAttribPointer((GLuint)rhwAttribute_, 1, GL_FLOAT, GL_FALSE, sizeof(UiSpriteVertex), (const void *)offsetof(UiSpriteVertex, rhw));

		glUniform1f(useTextureUniform_, batchHasTexture_ ? 1.0f : 0.0f);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, batchHasTexture_ ? batchTexture_ : 0);

		glDrawArrays(GL_TRIANGLES, 0, (GLsizei)vertices_.size());

		glDisableVertexAttribArray((GLuint)positionAttribute_);
		glDisableVertexAttribArray((GLuint)texCoordAttribute_);
		glDisableVertexAttribArray((GLuint)colorAttribute_);
		glDisableVertexAttribArray((GLuint)specularAttribute_);
		glDisableVertexAttribArray((GLuint)fogColorAttribute_);
		glDisableVertexAttribArray((GLuint)fogAmountAttribute_);
		glDisableVertexAttribArray((GLuint)rhwAttribute_);
		glBindBuffer(GL_ARRAY_BUFFER, 0);

		vertices_.clear();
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

		float x0 = dst.x;
		float y0 = dst.y;
		float x1 = dst.x + dst.w;
		float y1 = dst.y + dst.h;

		const unsigned int channel = static_cast<unsigned int>(additive * 255.0f + 0.5f) & 0xffu;
		const unsigned int specular = channel | (channel << 8u) | (channel << 16u);
		UiSpriteVertex tl = { { x0, y0, 0.0f }, { u0, v0 }, rgba, specular };
		UiSpriteVertex tr = { { x1, y0, 0.0f }, { u1, v0 }, rgba, specular };
		UiSpriteVertex bl = { { x0, y1, 0.0f }, { u0, v1 }, rgba, specular };
		UiSpriteVertex br = { { x1, y1, 0.0f }, { u1, v1 }, rgba, specular };
		// Two triangles (no index buffer): TL,TR,BL and BL,TR,BR.
		vertices_.push_back(tl);
		vertices_.push_back(tr);
		vertices_.push_back(bl);
		vertices_.push_back(bl);
		vertices_.push_back(tr);
		vertices_.push_back(br);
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
