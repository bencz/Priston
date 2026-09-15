#include "Render/opengl/OpenGLStageRenderer.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Log/Log.h"
#include "smLib3d/smType.h"

namespace
{
	// Stage and actor colours are produced by smLib3d.  Color_R/G/B/A are signed
	// adjustments added by GeomVertex2D, so the shader applies the same saturated
	// addition instead of treating them as a multiplicative tint.  Lighting that
	// is not present in the game scene must not be invented in this shader.
const char *kVertexShaderSource = R"GLSL(#version 330 core
in vec3 aPosition;
in vec4 aLight;
in vec2 aTexCoord0;
in vec2 aTexCoord1;
in vec2 aTexCoord2;
in vec2 aTexCoord3;
in vec2 aTexCoord4;
in vec2 aTexCoord5;
in vec2 aTexCoord6;
in vec2 aTexCoord7;
uniform mat4 uWorldViewProjection;
uniform vec4 uColorAdjustment;
uniform vec4 uFogColor;
uniform vec4 uFogParameters;
uniform vec4 uColorClipParameters;
uniform vec4 uColorClipTarget;
uniform vec4 uTextureStage[8];
uniform vec4 uPointLightPositionRange[8];
uniform vec4 uPointLightColor[8];
uniform vec4 uPointLightParameters;
centroid out vec4 vDiffuse;
centroid out vec3 vSpecular;
centroid out vec2 vTexCoord[8];
out vec2 vTexCoordCenter[8];
out float vFogAmount;
vec4 EvaluatePointLights(vec3 worldPosition)
{
    vec4 contribution = vec4(0.0);
    int lightCount = int(uPointLightParameters.x + 0.5);
    for(int lightIndex = 0; lightIndex < 8; ++lightIndex)
    {
        if(lightIndex >= lightCount)
            break;
        vec3 offset = worldPosition - uPointLightPositionRange[lightIndex].xyz;
        float range = uPointLightPositionRange[lightIndex].w;
        float attenuation = max(1.0 - dot(offset, offset) / (range * range), 0.0);
        contribution += uPointLightColor[lightIndex] * attenuation;
    }
    return contribution;
}
void main()
{
    gl_Position = uWorldViewProjection * vec4(aPosition, 1.0);
    // Shared matrices use Direct3D's [0,1] NDC depth. Convert only the clip
    // coordinate consumed by OpenGL.
    gl_Position.z = gl_Position.z * 2.0 - gl_Position.w;
    vec4 legacyLight = aLight + uColorAdjustment;
    legacyLight += EvaluatePointLights(aPosition);
    vDiffuse = clamp(legacyLight, 0.0, 255.0) / 255.0;
    vSpecular = clamp(legacyLight.rgb - vec3(256.0), 0.0, 255.0) / 255.0;
    float colorClipLevel = uColorClipParameters.x > 0.5
        ? clamp(floor(max(gl_Position.w - uColorClipParameters.y, 0.0)
            * uColorClipParameters.z), 0.0, 255.0) / 256.0
        : 0.0;
    vDiffuse *= 1.0 - colorClipLevel;
    vSpecular = mix(vSpecular, uColorClipTarget.rgb, colorClipLevel);
    vTexCoord[0] = aTexCoord0 + uTextureStage[0].xy;
    vTexCoord[1] = aTexCoord1 + uTextureStage[1].xy;
    vTexCoord[2] = aTexCoord2 + uTextureStage[2].xy;
    vTexCoord[3] = aTexCoord3 + uTextureStage[3].xy;
    vTexCoord[4] = aTexCoord4 + uTextureStage[4].xy;
    vTexCoord[5] = aTexCoord5 + uTextureStage[5].xy;
    vTexCoord[6] = aTexCoord6 + uTextureStage[6].xy;
    vTexCoord[7] = aTexCoord7 + uTextureStage[7].xy;
    for(int stage = 0; stage < 8; ++stage)
        vTexCoordCenter[stage] = vTexCoord[stage];
    vFogAmount = uFogParameters.x > 0.5
        ? clamp((gl_Position.w - uFogParameters.y) * uFogParameters.z, 0.0, 1.0)
        : 0.0;
}
)GLSL";

// Keep derivatives from the unshifted interpolator so animated UV offsets do not
// perturb mip selection.  The same colour/alpha contract is used by D3D11.
const char *kFragmentShaderSource = R"GLSL(#version 330 core
out vec4 fragmentColor;
uniform sampler2D uTexture[8];
uniform vec4 uTextureStage[8];
uniform float uAlphaRef;
uniform vec4 uFogColor;
centroid in vec4 vDiffuse;
centroid in vec3 vSpecular;
centroid in vec2 vTexCoord[8];
in vec2 vTexCoordCenter[8];
in float vFogAmount;

vec3 ApplyTextureOperation(float encoded, vec3 textureColor, vec3 currentColor)
{
    int operation = int(encoded + 0.5);
    vec3 result = textureColor * currentColor;
    if(operation == 2) result = textureColor;
    else if(operation == 3) result = currentColor;
    else if(operation == 5) result = textureColor * currentColor * 2.0;
    else if(operation == 6) result = textureColor * currentColor * 4.0;
    else if(operation == 7) result = textureColor + currentColor;
    else if(operation == 8) result = textureColor + currentColor - vec3(0.5);
    else if(operation == 9) result = (textureColor + currentColor - vec3(0.5)) * 2.0;
    else if(operation == 10) result = textureColor - currentColor;
    return clamp(result, vec3(0.0), vec3(1.0));
}

void main()
{
    vec4 color = vDiffuse;
    // SetD3DRendState uses TEXTURE as argument 1 and CURRENT as argument 2.
    // Preserve every operation accepted by the legacy material file contract;
    // alpha remains MODULATE exactly as configured by smRender.
#define APPLY_STAGE(I) if (uTextureStage[I].z > 0.5) { \
        vec4 sampleColor = textureGrad(uTexture[I], vTexCoord[I], \
            dFdx(vTexCoordCenter[I]), dFdy(vTexCoordCenter[I])); \
        color.rgb = ApplyTextureOperation(uTextureStage[I].w, sampleColor.rgb, color.rgb); \
        color.a *= sampleColor.a; }
    APPLY_STAGE(0)
    APPLY_STAGE(1)
    APPLY_STAGE(2)
    APPLY_STAGE(3)
    APPLY_STAGE(4)
    APPLY_STAGE(5)
    APPLY_STAGE(6)
    APPLY_STAGE(7)
#undef APPLY_STAGE
    color.rgb = clamp(color.rgb + vSpecular, 0.0, 1.0);
    if (color.a < uAlphaRef)
    {
        discard;
    }
    color.rgb = mix(color.rgb, uFogColor.rgb, vFogAmount);
    fragmentColor = color;
}
)GLSL";

const char *kSkinnedVertexShaderSource = R"GLSL(#version 330 core
in vec3 aPosition;
in float aBoneIndex;
in vec4 aLight;
in vec2 aTexCoord0;
in vec2 aTexCoord1;
in vec2 aTexCoord2;
in vec2 aTexCoord3;
in vec2 aTexCoord4;
in vec2 aTexCoord5;
in vec2 aTexCoord6;
in vec2 aTexCoord7;
uniform mat4 uWorldViewProjection;
uniform vec4 uColorAdjustment;
uniform vec4 uFogColor;
uniform vec4 uFogParameters;
uniform vec4 uColorClipParameters;
uniform vec4 uColorClipTarget;
uniform vec4 uTextureStage[8];
uniform mat4 uBones[64];
uniform vec4 uPointLightPositionRange[8];
uniform vec4 uPointLightColor[8];
uniform vec4 uPointLightParameters;
centroid out vec4 vDiffuse;
centroid out vec3 vSpecular;
centroid out vec2 vTexCoord[8];
out vec2 vTexCoordCenter[8];
out float vFogAmount;
vec4 EvaluatePointLights(vec3 worldPosition)
{
    vec4 contribution = vec4(0.0);
    int lightCount = int(uPointLightParameters.x + 0.5);
    for(int lightIndex = 0; lightIndex < 8; ++lightIndex)
    {
        if(lightIndex >= lightCount)
            break;
        vec3 offset = worldPosition - uPointLightPositionRange[lightIndex].xyz;
        float range = uPointLightPositionRange[lightIndex].w;
        float attenuation = max(1.0 - dot(offset, offset) / (range * range), 0.0);
        contribution += uPointLightColor[lightIndex] * attenuation;
    }
    return contribution;
}
void main()
{
    mat4 bone = uBones[int(aBoneIndex + 0.5)];
    vec4 worldPosition = bone * vec4(aPosition, 1.0);
    gl_Position = uWorldViewProjection * vec4(worldPosition.xyz, 1.0);
    gl_Position.z = gl_Position.z * 2.0 - gl_Position.w;
    vec4 legacyLight = aLight + uColorAdjustment;
    legacyLight += EvaluatePointLights(worldPosition.xyz);
    vDiffuse = clamp(legacyLight, 0.0, 255.0) / 255.0;
    vSpecular = clamp(legacyLight.rgb - vec3(256.0), 0.0, 255.0) / 255.0;
    float colorClipLevel = uColorClipParameters.x > 0.5
        ? clamp(floor(max(gl_Position.w - uColorClipParameters.y, 0.0)
            * uColorClipParameters.z), 0.0, 255.0) / 256.0
        : 0.0;
    vDiffuse *= 1.0 - colorClipLevel;
    vSpecular = mix(vSpecular, uColorClipTarget.rgb, colorClipLevel);
    vTexCoord[0] = aTexCoord0 + uTextureStage[0].xy;
    vTexCoord[1] = aTexCoord1 + uTextureStage[1].xy;
    vTexCoord[2] = aTexCoord2 + uTextureStage[2].xy;
    vTexCoord[3] = aTexCoord3 + uTextureStage[3].xy;
    vTexCoord[4] = aTexCoord4 + uTextureStage[4].xy;
    vTexCoord[5] = aTexCoord5 + uTextureStage[5].xy;
    vTexCoord[6] = aTexCoord6 + uTextureStage[6].xy;
    vTexCoord[7] = aTexCoord7 + uTextureStage[7].xy;
    for(int stage = 0; stage < 8; ++stage)
        vTexCoordCenter[stage] = vTexCoord[stage];
    vFogAmount = uFogParameters.x > 0.5
        ? clamp((gl_Position.w - uFogParameters.y) * uFogParameters.z, 0.0, 1.0)
        : 0.0;
}
)GLSL";

bool CheckShader(GLuint shader, const char *label)
{
	GLint ok = GL_FALSE;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (ok == GL_TRUE)
		return true;

	char log[1024] = {};
	glGetShaderInfoLog(shader, sizeof(log), 0, log);
	Log::getInstance()->output(LOG_ERROR, "OpenGL %s shader compile failed: %s", label, log);
	return false;
}

	bool CheckProgram(GLuint program)
	{
		GLint ok = GL_FALSE;
		glGetProgramiv(program, GL_LINK_STATUS, &ok);
		if(ok == GL_TRUE)
			return true;

		char log[1024] = {};
		glGetProgramInfoLog(program, sizeof(log), 0, log);
		Log::getInstance()->output(LOG_ERROR, "OpenGL stage shader link failed: %s", log);
		return false;
	}

	GLuint CompileShader(GLenum type, const char *source, const char *label)
	{
		GLuint shader = glCreateShader(type);
		if(!shader)
			return 0;
		glShaderSource(shader, 1, &source, 0);
		glCompileShader(shader);
		if(!CheckShader(shader, label))
		{
			glDeleteShader(shader);
			return 0;
		}
		return shader;
	}

	// Links a program from a vertex + fragment source, binding the given attribute
	// names to sequential locations 0..n-1 (NULL-terminated list).
	GLuint LinkProgram(const char *vsSource, const char *fsSource, const char *label, const char *const *attributes)
	{
		GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, vsSource, label);
		GLuint fragmentShader = CompileShader(GL_FRAGMENT_SHADER, fsSource, label);
		if(!vertexShader || !fragmentShader)
		{
			if(vertexShader)
				glDeleteShader(vertexShader);
			if(fragmentShader)
				glDeleteShader(fragmentShader);
			return 0;
		}

		GLuint program = glCreateProgram();
		glAttachShader(program, vertexShader);
		glAttachShader(program, fragmentShader);
		for(int i = 0; attributes && attributes[i]; ++i)
			glBindAttribLocation(program, (GLuint)i, attributes[i]);
		glLinkProgram(program);
		glDeleteShader(vertexShader);
		glDeleteShader(fragmentShader);

		if(!CheckProgram(program))
		{
			glDeleteProgram(program);
			return 0;
		}
		return program;
	}

	void SetBlendState(int blendType)
	{
		switch(blendType)
		{
		case SMMAT_BLEND_NONE:
			glDisable(GL_BLEND);
			glBlendFunc(GL_ONE, GL_ZERO);
			break;
		case SMMAT_BLEND_COLOR:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR);
			break;
		case SMMAT_BLEND_SHADOW:
			glEnable(GL_BLEND);
			glBlendFunc(GL_ZERO, GL_SRC_COLOR);
			break;
		case SMMAT_BLEND_LAMP:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			break;
		case SMMAT_BLEND_ADDCOLOR:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_COLOR, GL_ONE);
			break;
		case SMMAT_BLEND_INVSHADOW:
			glEnable(GL_BLEND);
			glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR);
			break;
		case SMMAT_BLEND_ALPHA:
		default:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			break;
		}
	}

	bool BindMaterialTextureStages(const Priston::Render::MeshBatch &batch, DWORD renderTime,
		const Priston::Render::OpenGLBatchTextureSet *textures,
		const GLint *textureUniforms, const GLint *stageUniforms, int opacityStage = -1)
	{
		using namespace Priston::Render;
		if(!textures)
			return false;

		unsigned int baseCount = BatchBaseTextureStageCount(batch);
		bool enabled[kMaxMaterialTextureStages] = {};
		if(opacityStage >= 0)
		{
			if(static_cast<unsigned int>(opacityStage) >= kMaxMaterialTextureStages ||
				!ResolveBatchTexture(batch, renderTime, static_cast<unsigned int>(opacityStage)) ||
				!textures->stages[opacityStage])
				return false;
			enabled[opacityStage] = true;
		}
		else
		{
			if(baseCount == 0 || !ResolveBatchTexture(batch, renderTime, 0) || !textures->stages[0])
				return false;
			for(unsigned int stage = 0; stage < baseCount; ++stage)
			{
				if(!ResolveBatchTexture(batch, renderTime, stage) || !textures->stages[stage])
					break;
				enabled[stage] = true;
			}
		}

		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			glActiveTexture(GL_TEXTURE0 + stage);
			glBindTexture(GL_TEXTURE_2D, enabled[stage] ? textures->stages[stage] : 0);
			glUniform1i(textureUniforms[stage], static_cast<GLint>(stage));
			float uOffset = 0.0f;
			float vOffset = 0.0f;
			if(enabled[stage])
				BatchTextureOffset(batch, stage, renderTime, &uOffset, &vOffset);
			const unsigned int operation = opacityStage >= 0 ? D3DTOP_MODULATE
				: batch.textureStageOperation[stage];
			glUniform4f(stageUniforms[stage], uOffset, vOffset, enabled[stage] ? 1.0f : 0.0f,
				enabled[stage] ? static_cast<float>(operation) : 0.0f);
		}
		glActiveTexture(GL_TEXTURE0);
		return true;
	}

	void UploadPointLights(const Priston::Render::StageShaderConstants &constants,
		GLint positionRangeUniform, GLint colorUniform, GLint parametersUniform)
	{
		glUniform4fv(positionRangeUniform,
			Priston::Render::kMaxBatchPointLights,
			&constants.pointLightPositionRange[0][0]);
		glUniform4fv(colorUniform,
			Priston::Render::kMaxBatchPointLights,
			&constants.pointLightColor[0][0]);
		glUniform4fv(parametersUniform, 1, constants.pointLightParameters);
	}
}

namespace Priston
{
namespace Render
{
		OpenGLStageRenderer::OpenGLStageRenderer() :
			program_(0),
			positionAttribute_(-1),
			colorAttribute_(-1),
			worldViewProjectionUniform_(-1),
			colorAdjustmentUniform_(-1),
			fogColorUniform_(-1),
			fogParametersUniform_(-1),
			colorClipParametersUniform_(-1),
			colorClipTargetUniform_(-1),
			pointLightPositionRangeUniform_(-1),
			pointLightColorUniform_(-1),
			pointLightParametersUniform_(-1),
			alphaRefUniform_(-1),
			skinnedProgram_(0),
			skinnedPositionAttribute_(-1),
			skinnedBoneIndexAttribute_(-1),
			skinnedColorAttribute_(-1),
			skinnedWvpUniform_(-1),
			skinnedColorAdjustmentUniform_(-1),
			skinnedFogColorUniform_(-1),
			skinnedFogParametersUniform_(-1),
			skinnedColorClipParametersUniform_(-1),
			skinnedColorClipTargetUniform_(-1),
			skinnedPointLightPositionRangeUniform_(-1),
			skinnedPointLightColorUniform_(-1),
			skinnedPointLightParametersUniform_(-1),
			skinnedAlphaRefUniform_(-1),
			skinnedBonesUniform_(-1)
		{
			for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			{
				texCoordAttributes_[stage] = -1;
				textureUniforms_[stage] = -1;
				textureStageUniforms_[stage] = -1;
				skinnedTexCoordAttributes_[stage] = -1;
				skinnedTextureUniforms_[stage] = -1;
				skinnedTextureStageUniforms_[stage] = -1;
			}
		}

	OpenGLStageRenderer::~OpenGLStageRenderer()
	{
		Shutdown();
	}

	bool OpenGLStageRenderer::Initialize(OpenGLRenderBackend *)
	{
		Shutdown();

		// Unconditional GL info dump so we always know the driver (llvmpipe vs a
		// real GPU) and GLSL version, independent of any feature detection.
		Log::getInstance()->output(LOG_DEBUG, "OpenGL info: vendor=%s renderer=%s version=%s glsl=%s", (const char *)glGetString(GL_VENDOR) ? (const char *)glGetString(GL_VENDOR) : "(null)",
								   (const char *)glGetString(GL_RENDERER) ? (const char *)glGetString(GL_RENDERER) : "(null)", (const char *)glGetString(GL_VERSION) ? (const char *)glGetString(GL_VERSION) : "(null)",
								   (const char *)glGetString(GL_SHADING_LANGUAGE_VERSION) ? (const char *)glGetString(GL_SHADING_LANGUAGE_VERSION) : "(null)");

		const char *stageAttribs[] = {"aPosition", "aLight", "aTexCoord0", "aTexCoord1",
			"aTexCoord2", "aTexCoord3", "aTexCoord4", "aTexCoord5", "aTexCoord6", "aTexCoord7", 0};
		program_ = LinkProgram(kVertexShaderSource, kFragmentShaderSource, "stage", stageAttribs);
		if (!program_)
		{
			return false;
		}

		positionAttribute_ = glGetAttribLocation(program_, "aPosition");
		colorAttribute_ = glGetAttribLocation(program_, "aLight");
		worldViewProjectionUniform_ = glGetUniformLocation(program_, "uWorldViewProjection");
		colorAdjustmentUniform_ = glGetUniformLocation(program_, "uColorAdjustment");
		fogColorUniform_ = glGetUniformLocation(program_, "uFogColor");
		fogParametersUniform_ = glGetUniformLocation(program_, "uFogParameters");
		colorClipParametersUniform_ = glGetUniformLocation(program_, "uColorClipParameters");
		colorClipTargetUniform_ = glGetUniformLocation(program_, "uColorClipTarget");
		pointLightPositionRangeUniform_ = glGetUniformLocation(program_, "uPointLightPositionRange[0]");
		pointLightColorUniform_ = glGetUniformLocation(program_, "uPointLightColor[0]");
		pointLightParametersUniform_ = glGetUniformLocation(program_, "uPointLightParameters");
		alphaRefUniform_ = glGetUniformLocation(program_, "uAlphaRef");
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			char name[32];
			snprintf(name, sizeof(name), "aTexCoord%u", stage);
			texCoordAttributes_[stage] = glGetAttribLocation(program_, name);
			snprintf(name, sizeof(name), "uTexture[%u]", stage);
			textureUniforms_[stage] = glGetUniformLocation(program_, name);
			snprintf(name, sizeof(name), "uTextureStage[%u]", stage);
			textureStageUniforms_[stage] = glGetUniformLocation(program_, name);
		}
		if(positionAttribute_ < 0 ||
			colorAttribute_ < 0 ||
			worldViewProjectionUniform_ < 0 || colorAdjustmentUniform_ < 0 ||
			fogColorUniform_ < 0 || fogParametersUniform_ < 0 ||
			colorClipParametersUniform_ < 0 || colorClipTargetUniform_ < 0 ||
			pointLightPositionRangeUniform_ < 0 || pointLightColorUniform_ < 0 ||
			pointLightParametersUniform_ < 0 || alphaRefUniform_ < 0)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL stage shader interface is incomplete; refusing a partially initialized renderer");
			Shutdown();
			return false;
		}

		// Actors share the material fragment shader and add only the bone palette.
		const char *skinnedAttribs[] = {"aPosition", "aBoneIndex", "aLight", "aTexCoord0", "aTexCoord1",
			"aTexCoord2", "aTexCoord3", "aTexCoord4", "aTexCoord5", "aTexCoord6", "aTexCoord7", 0};
		skinnedProgram_ = LinkProgram(kSkinnedVertexShaderSource, kFragmentShaderSource, "skinned", skinnedAttribs);
		if (skinnedProgram_)
		{
			skinnedPositionAttribute_ = glGetAttribLocation(skinnedProgram_, "aPosition");
			skinnedBoneIndexAttribute_ = glGetAttribLocation(skinnedProgram_, "aBoneIndex");
			skinnedColorAttribute_ = glGetAttribLocation(skinnedProgram_, "aLight");
			skinnedWvpUniform_ = glGetUniformLocation(skinnedProgram_, "uWorldViewProjection");
			skinnedColorAdjustmentUniform_ = glGetUniformLocation(skinnedProgram_, "uColorAdjustment");
			skinnedFogColorUniform_ = glGetUniformLocation(skinnedProgram_, "uFogColor");
			skinnedFogParametersUniform_ = glGetUniformLocation(skinnedProgram_, "uFogParameters");
			skinnedColorClipParametersUniform_ = glGetUniformLocation(skinnedProgram_, "uColorClipParameters");
			skinnedColorClipTargetUniform_ = glGetUniformLocation(skinnedProgram_, "uColorClipTarget");
			skinnedPointLightPositionRangeUniform_ = glGetUniformLocation(skinnedProgram_, "uPointLightPositionRange[0]");
			skinnedPointLightColorUniform_ = glGetUniformLocation(skinnedProgram_, "uPointLightColor[0]");
			skinnedPointLightParametersUniform_ = glGetUniformLocation(skinnedProgram_, "uPointLightParameters");
			skinnedAlphaRefUniform_ = glGetUniformLocation(skinnedProgram_, "uAlphaRef");
			skinnedBonesUniform_ = glGetUniformLocation(skinnedProgram_, "uBones");
			for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			{
				char name[32];
				snprintf(name, sizeof(name), "aTexCoord%u", stage);
				skinnedTexCoordAttributes_[stage] = glGetAttribLocation(skinnedProgram_, name);
				snprintf(name, sizeof(name), "uTexture[%u]", stage);
				skinnedTextureUniforms_[stage] = glGetUniformLocation(skinnedProgram_, name);
				snprintf(name, sizeof(name), "uTextureStage[%u]", stage);
				skinnedTextureStageUniforms_[stage] = glGetUniformLocation(skinnedProgram_, name);
			}
		}

		if(!skinnedProgram_)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL stage initialization failed: actor shader is unavailable");
			Shutdown();
			return false;
		}

		const bool skinnedInterface = skinnedPositionAttribute_ >= 0 &&
			skinnedBoneIndexAttribute_ >= 0 &&
			skinnedColorAttribute_ >= 0 &&
			skinnedWvpUniform_ >= 0 && skinnedColorAdjustmentUniform_ >= 0 &&
			skinnedFogColorUniform_ >= 0 && skinnedFogParametersUniform_ >= 0 &&
			skinnedColorClipParametersUniform_ >= 0 && skinnedColorClipTargetUniform_ >= 0 &&
			skinnedPointLightPositionRangeUniform_ >= 0 && skinnedPointLightColorUniform_ >= 0 &&
			skinnedPointLightParametersUniform_ >= 0 &&
			skinnedAlphaRefUniform_ >= 0 &&
			skinnedBonesUniform_ >= 0;
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			if(texCoordAttributes_[stage] < 0 || textureUniforms_[stage] < 0 || textureStageUniforms_[stage] < 0 ||
				skinnedTexCoordAttributes_[stage] < 0 || skinnedTextureUniforms_[stage] < 0 ||
				skinnedTextureStageUniforms_[stage] < 0)
			{
				Log::getInstance()->output(LOG_ERROR,
					"OpenGL material shader stage %u interface is incomplete", stage);
				Shutdown();
				return false;
			}
		}
		if(!skinnedInterface)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL actor shader interface is incomplete");
			Shutdown();
			return false;
		}

		return true;
	}

	void OpenGLStageRenderer::Shutdown()
	{
		if (program_)
		{
			glDeleteProgram(program_);
		}
		program_ = 0;
		if (skinnedProgram_)
		{
			glDeleteProgram(skinnedProgram_);
		}
		skinnedProgram_ = 0;
	}

	void OpenGLStageRenderer::Draw(OpenGLRenderBackend *, const OpenGLMesh &mesh,
		const StageShaderConstants &constants, const FramePointLights &frameLights,
		DWORD renderTime,
		bool depthWriteEnabled,
		const std::vector<OpenGLBatchTextureSet> *batchTextures)
	{
		if (mesh.Empty())
		{
			return;
		}

		if (!program_ || !mesh.HasGpuBuffers())
		{
			return;
		}

		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glUseProgram(program_);
		glUniformMatrix4fv(worldViewProjectionUniform_, 1, GL_FALSE, constants.worldViewProjection);
		glUniform4fv(colorAdjustmentUniform_, 1, constants.colorAdjustment);
		glUniform4fv(fogColorUniform_, 1, constants.fogColor);
		glUniform4fv(fogParametersUniform_, 1, constants.fogParameters);
		glUniform4fv(colorClipParametersUniform_, 1, constants.colorClipParameters);
		glUniform4fv(colorClipTargetUniform_, 1, constants.colorClipTarget);
		glFrontFace(GL_CCW);
		glCullFace(GL_BACK);

		if (mesh.HasGpuBuffers())
		{
			glBindBuffer(GL_ARRAY_BUFFER, mesh.VertexBuffer());
			glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.IndexBuffer());
		}
		else
		{
			glBindBuffer(GL_ARRAY_BUFFER, 0);
			glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
		}
		glEnableVertexAttribArray((GLuint)positionAttribute_);
		glEnableVertexAttribArray((GLuint)colorAttribute_);
		glVertexAttribPointer((GLuint)positionAttribute_, 3, GL_FLOAT, GL_FALSE, sizeof(WorldVertex), reinterpret_cast<const void *>(offsetof(WorldVertex, x)));
		glVertexAttribPointer((GLuint)colorAttribute_, 4, GL_SHORT, GL_FALSE, sizeof(WorldVertex), reinterpret_cast<const void *>(offsetof(WorldVertex, light)));
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			glEnableVertexAttribArray(static_cast<GLuint>(texCoordAttributes_[stage]));
			glVertexAttribPointer(static_cast<GLuint>(texCoordAttributes_[stage]), 2, GL_FLOAT, GL_FALSE,
				sizeof(WorldVertex), reinterpret_cast<const void *>(offsetof(WorldVertex, uv) + stage * sizeof(float) * 2));
		}

		const std::vector<MeshBatch> &batches = mesh.Batches();
		if (batches.empty())
		{
			StageShaderConstants drawConstants = constants;
			SelectBatchPointLights(frameLights, nullptr, nullptr, &drawConstants);
			UploadPointLights(drawConstants, pointLightPositionRangeUniform_,
				pointLightColorUniform_, pointLightParametersUniform_);
			glUniform1f(alphaRefUniform_, 0.0f);
			for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
				glUniform4f(textureStageUniforms_[stage], 0.0f, 0.0f, 0.0f, 0.0f);
			glDepthMask(depthWriteEnabled ? GL_TRUE : GL_FALSE);
			SetBlendState(SMMAT_BLEND_NONE);
			const void *indexOffset = nullptr;
			++statistics_.submittedDraws;
			statistics_.submittedTriangles += mesh.IndexCount() / 3;
			glDrawElements(GL_TRIANGLES, (GLsizei)mesh.IndexCount(), GL_UNSIGNED_INT, indexOffset);
			glDisableVertexAttribArray((GLuint)positionAttribute_);
			glDisableVertexAttribArray((GLuint)colorAttribute_);
			for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
				glDisableVertexAttribArray(static_cast<GLuint>(texCoordAttributes_[stage]));
			glBindBuffer(GL_ARRAY_BUFFER, 0);
			glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
			glUseProgram(0);
			return;
		}

		// smRENDER3D collects ordinary materials first, walks its rear list in
		// reverse registration order, then repeats both groups for render_latter.
		// Preserve that contract because layered fog/fire is order dependent.
		for (int pass = 0; pass < 4; ++pass)
		{
			for (size_t order = 0; order < batches.size(); ++order)
			{
				const bool reverse = (pass & 1) != 0;
				const size_t i = reverse ? batches.size() - 1 - order : order;
				const MeshBatch &batch = batches[i];
				if (!batch.indexCount)
				{
					continue;
				}

				const OpenGLBatchTextureSet *textures = batchTextures && i < batchTextures->size()
					? &(*batchTextures)[i] : nullptr;
				const smTEXTUREHANDLE *texture = ResolveBatchTexture(batch, renderTime, 0);

				// Texture-bearing legacy materials must not turn into opaque vertex-
				// coloured geometry when their image is absent or fails to decode.
				if (!texture || !textures || !textures->stages[0])
					continue;

				bool alphaTest = BatchUsesAlphaTest(batch, texture);
				bool latePass = BatchUsesLatePass(batch);
				const bool renderLatter = BatchUsesRenderLatter(batch);
				if (latePass != reverse || renderLatter != (pass >= 2))
				{
					continue;
				}
				if (!VisibleBatch(batch, constants))
				{
					continue;
				}
				StageShaderConstants drawConstants = constants;
				SelectBatchPointLights(frameLights, &batch, nullptr, &drawConstants);
				UploadPointLights(drawConstants, pointLightPositionRangeUniform_,
					pointLightColorUniform_, pointLightParametersUniform_);

				if(!BindMaterialTextureStages(batch, renderTime, textures,
					textureUniforms_, textureStageUniforms_))
					continue;
				glUniform1f(alphaRefUniform_, alphaTest ? constants.alphaRef : 0.0f);

				int blendType = BatchBlendType(batch);
				if (blendType < 0 || blendType >= 7)
				{
					blendType = SMMAT_BLEND_ALPHA;
				}
				SetBlendState(blendType);
				glDepthMask(depthWriteEnabled && BatchWritesDepth(batch) ? GL_TRUE : GL_FALSE);
				if(batch.twoSided)
					glDisable(GL_CULL_FACE);
				else
					glEnable(GL_CULL_FACE);

				const void *indexOffset = reinterpret_cast<const void *>(static_cast<size_t>(batch.firstIndex) * sizeof(unsigned int));
				++statistics_.submittedDraws;
				statistics_.submittedTriangles += batch.indexCount / 3;
				glDrawElements(GL_TRIANGLES, (GLsizei)batch.indexCount, GL_UNSIGNED_INT, indexOffset);

				const int opacityStage = BatchSecondaryOpacityStage(batch);
				if(opacityStage >= 0 && BindMaterialTextureStages(batch, renderTime, textures,
					textureUniforms_, textureStageUniforms_, opacityStage))
				{
					SetBlendState(SMMAT_BLEND_ALPHA);
					++statistics_.submittedDraws;
					statistics_.submittedTriangles += batch.indexCount / 3;
					glDrawElements(GL_TRIANGLES, (GLsizei)batch.indexCount, GL_UNSIGNED_INT, indexOffset);
				}
			}
		}

		glDepthMask(GL_TRUE);
		glDisable(GL_CULL_FACE);
		glDisableVertexAttribArray((GLuint)positionAttribute_);
		glDisableVertexAttribArray((GLuint)colorAttribute_);
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			glDisableVertexAttribArray(static_cast<GLuint>(texCoordAttributes_[stage]));
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
		glUseProgram(0);
	}

	void OpenGLStageRenderer::DrawSkinned(
		OpenGLRenderBackend *,
		GLuint vertexBuffer,
		GLuint indexBuffer,
		const std::vector<MeshBatch> &batches,
		const float *palette,
		int boneCount,
		const StageShaderConstants &constants,
		const FramePointLights &frameLights,
		const float worldAnchor[3],
		DWORD renderTime,
		bool depthWriteEnabled,
		const std::vector<OpenGLBatchTextureSet> *batchTextures)
	{
		if(!skinnedProgram_ || !vertexBuffer || !indexBuffer || batches.empty() || !palette || boneCount <= 0)
			return;

		if(boneCount > kOpenGLMaxBones)
			boneCount = kOpenGLMaxBones;

		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glUseProgram(skinnedProgram_);
		glUniformMatrix4fv(skinnedWvpUniform_, 1, GL_FALSE, constants.worldViewProjection);
		glUniform4fv(skinnedColorAdjustmentUniform_, 1, constants.colorAdjustment);
		glUniform4fv(skinnedFogColorUniform_, 1, constants.fogColor);
		glUniform4fv(skinnedFogParametersUniform_, 1, constants.fogParameters);
		glUniform4fv(skinnedColorClipParametersUniform_, 1, constants.colorClipParameters);
		glUniform4fv(skinnedColorClipTargetUniform_, 1, constants.colorClipTarget);
		StageShaderConstants drawConstants = constants;
		SelectBatchPointLights(frameLights, nullptr, worldAnchor, &drawConstants);
		UploadPointLights(drawConstants, skinnedPointLightPositionRangeUniform_,
			skinnedPointLightColorUniform_, skinnedPointLightParametersUniform_);
		glUniformMatrix4fv(skinnedBonesUniform_, boneCount, GL_FALSE, palette);
		glFrontFace(GL_CCW);
		glCullFace(GL_BACK);

		glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer);
		glEnableVertexAttribArray((GLuint)skinnedPositionAttribute_);
		glEnableVertexAttribArray((GLuint)skinnedBoneIndexAttribute_);
		glEnableVertexAttribArray((GLuint)skinnedColorAttribute_);
		glVertexAttribPointer((GLuint)skinnedPositionAttribute_, 3, GL_FLOAT, GL_FALSE, sizeof(GLSkinnedVertex), (const void *)offsetof(GLSkinnedVertex, position));
		glVertexAttribPointer((GLuint)skinnedBoneIndexAttribute_, 1, GL_FLOAT, GL_FALSE, sizeof(GLSkinnedVertex), (const void *)offsetof(GLSkinnedVertex, boneIndex));
		glVertexAttribPointer((GLuint)skinnedColorAttribute_, 4, GL_SHORT, GL_FALSE, sizeof(GLSkinnedVertex), (const void *)offsetof(GLSkinnedVertex, light));
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			glEnableVertexAttribArray(static_cast<GLuint>(skinnedTexCoordAttributes_[stage]));
			glVertexAttribPointer(static_cast<GLuint>(skinnedTexCoordAttributes_[stage]), 2, GL_FLOAT, GL_FALSE,
				sizeof(GLSkinnedVertex), reinterpret_cast<const void *>(offsetof(GLSkinnedVertex, uv) + stage * sizeof(float) * 2));
		}

		for(int pass = 0; pass < 4; ++pass)
		{
			for(size_t order = 0; order < batches.size(); ++order)
			{
				const bool reverse = (pass & 1) != 0;
				const size_t i = reverse ? batches.size() - 1 - order : order;
				const MeshBatch &batch = batches[i];
				if (!batch.indexCount)
				{
					continue;
				}

				const OpenGLBatchTextureSet *textures = batchTextures && i < batchTextures->size()
					? &(*batchTextures)[i] : nullptr;
				const smTEXTUREHANDLE *texture = ResolveBatchTexture(batch, renderTime, 0);

				if(!texture || !textures || !textures->stages[0])
					continue;

				bool alphaTest = BatchUsesAlphaTest(batch, texture);
				bool latePass = BatchUsesLatePass(batch);
				const bool renderLatter = BatchUsesRenderLatter(batch);
				if (latePass != reverse || renderLatter != (pass >= 2))
				{
					continue;
				}
				if (!VisibleBatch(batch, constants))
				{
					continue;
				}

				if(!BindMaterialTextureStages(batch, renderTime, textures,
					skinnedTextureUniforms_, skinnedTextureStageUniforms_))
					continue;
				glUniform1f(skinnedAlphaRefUniform_, alphaTest ? constants.alphaRef : 0.0f);

				int blendType = BatchBlendType(batch);
				if(blendType < 0 || blendType >= 7)
					blendType = SMMAT_BLEND_ALPHA;
				SetBlendState(blendType);
				glDepthMask(depthWriteEnabled && BatchWritesDepth(batch) ? GL_TRUE : GL_FALSE);
				if(batch.twoSided)
					glDisable(GL_CULL_FACE);
				else
					glEnable(GL_CULL_FACE);

				const void *indexOffset = (const void *)((size_t)batch.firstIndex * sizeof(unsigned int));
				++statistics_.submittedDraws;
				statistics_.submittedTriangles += batch.indexCount / 3;
				glDrawElements(GL_TRIANGLES, (GLsizei)batch.indexCount, GL_UNSIGNED_INT, indexOffset);

				const int opacityStage = BatchSecondaryOpacityStage(batch);
				if(opacityStage >= 0 && BindMaterialTextureStages(batch, renderTime, textures,
					skinnedTextureUniforms_, skinnedTextureStageUniforms_, opacityStage))
				{
					SetBlendState(SMMAT_BLEND_ALPHA);
					++statistics_.submittedDraws;
					statistics_.submittedTriangles += batch.indexCount / 3;
					glDrawElements(GL_TRIANGLES, (GLsizei)batch.indexCount, GL_UNSIGNED_INT, indexOffset);
				}
			}
		}

		glDepthMask(GL_TRUE);
		glDisable(GL_CULL_FACE);
		glDisableVertexAttribArray((GLuint)skinnedPositionAttribute_);
		glDisableVertexAttribArray((GLuint)skinnedBoneIndexAttribute_);
		glDisableVertexAttribArray((GLuint)skinnedColorAttribute_);
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			glDisableVertexAttribArray(static_cast<GLuint>(skinnedTexCoordAttributes_[stage]));
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
		glUseProgram(0);
	}

}
}
