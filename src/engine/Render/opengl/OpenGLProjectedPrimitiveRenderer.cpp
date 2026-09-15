#include "Render/opengl/OpenGLProjectedPrimitiveRenderer.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>

#include "Log/Log.h"
#include "Render/opengl/OpenGLRenderBackend.h"

namespace Priston
{
namespace Render
{
	namespace
	{
		const char *kVertexShader = R"GLSL(#version 330 core
in vec3 aPosition;
in float aRhw;
in vec4 aDiffuse;
in vec4 aSpecular;
in vec4 aFogColor;
in float aFogAmount;
in vec2 aUv0;
in vec2 aUv1;
in vec2 aUv2;
in vec2 aUv3;
in vec2 aUv4;
in vec2 aUv5;
in vec2 aUv6;
in vec2 aUv7;
uniform mat4 uOrtho;
out vec4 vDiffuse;
out vec3 vSpecular;
out vec4 vFogColor;
out float vFogAmount;
out vec2 vUv[8];
void main()
{
    vec4 projected = uOrtho * vec4(aPosition, 1.0);
    float clipW = aRhw > 0.0000001 ? 1.0 / aRhw : 1.0;
    gl_Position = vec4(projected.xyz * clipW, clipW);
    vDiffuse = aDiffuse;
    vSpecular = aSpecular.rgb;
    vFogColor = aFogColor;
    vFogAmount = aFogAmount;
    vUv[0] = aUv0; vUv[1] = aUv1; vUv[2] = aUv2; vUv[3] = aUv3;
    vUv[4] = aUv4; vUv[5] = aUv5; vUv[6] = aUv6; vUv[7] = aUv7;
}
)GLSL";

		const char *kFragmentShader = R"GLSL(#version 330 core
out vec4 fragmentColor;
uniform sampler2D uTexture[8];
uniform vec4 uColorState[8];
uniform vec4 uAlphaState[8];
uniform vec4 uTextureFactor;
uniform float uAlphaRef;
in vec4 vDiffuse;
in vec3 vSpecular;
in vec4 vFogColor;
in float vFogAmount;
in vec2 vUv[8];

vec4 SelectArgument(float encoded, vec4 textureColor, vec4 currentColor)
{
    int value = int(encoded + 0.5);
    int argument = value & 3;
    vec4 selected = currentColor;
    if(argument == 0) selected = vDiffuse;
    else if(argument == 2) selected = textureColor;
    else if(argument == 3) selected = uTextureFactor;
    if((value & 4) != 0) selected = vec4(1.0) - selected;
    if((value & 8) != 0) selected = vec4(selected.a);
    return selected;
}

vec3 ApplyColor(float encoded, vec3 argument1, vec3 argument2)
{
    int operation = int(encoded + 0.5);
    vec3 result = argument1 * argument2;
    if(operation == 1) result = argument1;
    else if(operation == 2) result = argument2;
    else if(operation == 4) result = argument1 * argument2 * 2.0;
    else if(operation == 5) result = argument1 * argument2 * 4.0;
    else if(operation == 6) result = argument1 + argument2;
    else if(operation == 7) result = argument1 + argument2 - vec3(0.5);
    else if(operation == 8) result = (argument1 + argument2 - vec3(0.5)) * 2.0;
    else if(operation == 9) result = argument1 - argument2;
    return clamp(result, vec3(0.0), vec3(1.0));
}

float ApplyAlpha(float encoded, float argument1, float argument2)
{
    int operation = int(encoded + 0.5);
    float result = argument1 * argument2;
    if(operation == 1) result = argument1;
    else if(operation == 2) result = argument2;
    else if(operation == 4) result = argument1 * argument2 * 2.0;
    else if(operation == 5) result = argument1 * argument2 * 4.0;
    else if(operation == 6) result = argument1 + argument2;
    else if(operation == 7) result = argument1 + argument2 - 0.5;
    else if(operation == 8) result = (argument1 + argument2 - 0.5) * 2.0;
    else if(operation == 9) result = argument1 - argument2;
    return clamp(result, 0.0, 1.0);
}

void ApplyStage(inout vec4 currentColor, vec4 textureColor, vec4 colorState, vec4 alphaState)
{
    vec4 color1 = SelectArgument(colorState.y, textureColor, currentColor);
    vec4 color2 = SelectArgument(colorState.z, textureColor, currentColor);
    vec4 alpha1 = SelectArgument(alphaState.y, textureColor, currentColor);
    vec4 alpha2 = SelectArgument(alphaState.z, textureColor, currentColor);
    currentColor.rgb = ApplyColor(colorState.x, color1.rgb, color2.rgb);
    if(int(alphaState.x + 0.5) != 0)
        currentColor.a = ApplyAlpha(alphaState.x, alpha1.a, alpha2.a);
}

void main()
{
    vec4 color = vDiffuse;
#define APPLY_STAGE(I) if(uColorState[I].w > 0.5) { \
        vec4 textureColor = uAlphaState[I].w > 0.5 ? texture(uTexture[I], vUv[I]) : vec4(1.0); \
        ApplyStage(color, textureColor, uColorState[I], uAlphaState[I]); }
    APPLY_STAGE(0) APPLY_STAGE(1) APPLY_STAGE(2) APPLY_STAGE(3)
    APPLY_STAGE(4) APPLY_STAGE(5) APPLY_STAGE(6) APPLY_STAGE(7)
#undef APPLY_STAGE
    color.rgb = min(color.rgb + vSpecular, vec3(1.0));
    if(color.a < uAlphaRef) discard;
    color.rgb = mix(color.rgb, vFogColor.rgb, clamp(vFogAmount, 0.0, 1.0));
    fragmentColor = color;
}
)GLSL";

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
				++it;
				continue;
			}
			if(it->second.object)
				glDeleteQueries(1, &it->second.object);
			it = visibilityQueries_.erase(it);
		}
	}

	float OpenGLProjectedPrimitiveRenderer::TestDepthVisibility(
		OpenGLRenderBackend *context, std::uint64_t key,
		const ProjectedPrimitiveVertex *vertices, std::size_t count,
		int width, int height, float expectedSamples)
	{
		if(!program_ || !vertices || count == 0 || count % 3 != 0 ||
			width <= 0 || height <= 0 || expectedSamples <= 0.0f)
			return 1.0f;

		VisibilityQuery &query = visibilityQueries_[key];
		query.lastUsedFrame = frameIndex_;
		if(!query.object)
		{
			glGenQueries(1, &query.object);
			if(!query.object)
				return 1.0f;
		}

		if(query.pending)
		{
			GLuint available = GL_FALSE;
			glGetQueryObjectuiv(query.object, GL_QUERY_RESULT_AVAILABLE, &available);
			if(available == GL_TRUE)
			{
				GLuint samplesPassed = 0;
				glGetQueryObjectuiv(query.object, GL_QUERY_RESULT, &samplesPassed);
				query.coverage = std::clamp(
					static_cast<float>(samplesPassed) / query.normalizationSamples,
					0.0f, 1.0f);
				query.pending = false;
			}
		}

		constexpr std::uint64_t kQueryCadence = 4;
		const std::uint64_t querySlot = (key >> 4u) & (kQueryCadence - 1u);
		if(!query.pending && (query.lastIssuedFrame == 0 ||
			(frameIndex_ & (kQueryCadence - 1u)) == querySlot))
		{
			ProjectedPrimitiveState state = {};
			state.cullMode = CullMode::None;
			glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
			glBeginQuery(GL_SAMPLES_PASSED, query.object);
			Draw(context, vertices, count, nullptr, state, UiBlendMode::Opaque,
				UiDepthMode::Read, 0.0f, width, height);
			glEndQuery(GL_SAMPLES_PASSED);
			glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
			query.normalizationSamples = expectedSamples;
			query.pending = true;
			query.lastIssuedFrame = frameIndex_;
			++issuedVisibilityQueries_;
		}

		return query.coverage;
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
