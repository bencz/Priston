#include "Render/opengl/OpenGLStageRenderer.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Log/Log.h"
#include "Render/opengl/OpenGLVertexArray.h"
#include "smLib3d/smType.h"

namespace
{
	constexpr GLuint kStageConstantsBinding = 0;
	constexpr GLuint kBonePaletteBinding = 1;
	constexpr GLuint kActorLightingBinding = 2;
	constexpr GLsizeiptr kBonePaletteBytes =
		static_cast<GLsizeiptr>(Priston::Render::kMaxSkinningBones * 16 * sizeof(float));
	constexpr GLsizeiptr kActorLightingBytes = static_cast<GLsizeiptr>(
		Priston::Render::kMaxSkinningBones * sizeof(Priston::Render::ActorBoneLighting));
	constexpr float kShadowAlphaReference = 60.0f / 255.0f;
	static_assert(Priston::Render::kMaxSkinningBones == 128,
		"Update the GLSL bone palette declaration with the shared renderer contract");

	const char *kShaderVersion = "#version 330 core\n";

	// One OpenGL declaration mirrors StageShaderConstants for both programs and
	// both shader stages. The three scalar padding members intentionally share the
	// 16-byte slot that starts with uAlphaRef; a std140 vec3 would start a new slot
	// and break the backend-neutral C++/HLSL layout.
	const char *kStageConstantsSource = R"GLSL(
layout(std140) uniform StageConstants
{
    mat4 uWorldViewProjection;
    vec4 uColorAdjustment;
    vec4 uFogColor;
    vec4 uFogParameters;
    vec4 uColorClipParameters;
    vec4 uColorClipTarget;
    float uAlphaRef;
    float uPadding0;
    float uPadding1;
    float uPadding2;
    vec4 uTextureStage[8];
    vec4 uPointLightPositionRange[8];
    vec4 uPointLightColor[8];
    vec4 uPointLightParameters;
    mat4 uLightViewProjection[3];
    vec4 uShadowParameters;
    vec4 uShadowCascadeCoverage;
};
)GLSL";

	const char *kActorInterfaceSource = R"GLSL(
layout(std140) uniform BonePalette
{
    mat4 uBones[128];
};
struct ActorBoneLighting
{
    vec4 endpointNormal;
    vec4 legacyNormal;
};
layout(std140) uniform ActorLighting
{
    ActorBoneLighting uBoneLighting[128];
};
)GLSL";

	// Stage and actor colours are produced by smLib3d.  Color_R/G/B/A are signed
	// adjustments added by GeomVertex2D, so the shader applies the same saturated
	// addition instead of treating them as a multiplicative tint.  Lighting that
	// is not present in the game scene must not be invented in this shader.
const char *kVertexShaderSource = R"GLSL(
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
centroid out vec4 vDiffuse;
centroid out vec3 vSpecular;
centroid out vec2 vTexCoord[8];
out vec2 vTexCoordCenter[8];
out float vFogAmount;
out vec4 vLightPosition0;
out vec4 vLightPosition1;
out vec4 vLightPosition2;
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
    vLightPosition0 = uLightViewProjection[0] * vec4(aPosition, 1.0);
    vLightPosition1 = uLightViewProjection[1] * vec4(aPosition, 1.0);
    vLightPosition2 = uLightViewProjection[2] * vec4(aPosition, 1.0);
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
const char *kFragmentShaderSource = R"GLSL(
out vec4 fragmentColor;
uniform sampler2D uTexture[8];
uniform sampler2DShadow uShadowMap[3];
centroid in vec4 vDiffuse;
centroid in vec3 vSpecular;
centroid in vec2 vTexCoord[8];
in vec2 vTexCoordCenter[8];
in float vFogAmount;
in vec4 vLightPosition0;
in vec4 vLightPosition1;
in vec4 vLightPosition2;

bool InsideShadowCascade(vec3 projected, float coverage)
{
    return max(abs(projected.x), abs(projected.y)) < coverage &&
        projected.z >= 0.0 && projected.z <= 1.0;
}

float ShadowCascadeBlend(vec3 projected, float coverage)
{
    float width = max(uShadowCascadeCoverage.w, 0.001);
    return smoothstep(max(coverage - width, 0.0), coverage,
        max(abs(projected.x), abs(projected.y)));
}

vec2 ShadowReceiverGradient(vec3 projected)
{
    vec3 coordinate = vec3(projected.xy * 0.5 + 0.5, projected.z);
    vec3 dx = dFdx(coordinate);
    vec3 dy = dFdy(coordinate);
    // Normalize before testing the Jacobian. An absolute cutoff makes slope
    // compensation disappear as cascade scale or screen resolution changes.
    float derivativeScale = max(max(abs(dx.x), abs(dx.y)),
        max(abs(dy.x), abs(dy.y)));
    dx /= max(derivativeScale, 1e-20);
    dy /= max(derivativeScale, 1e-20);
    float determinant = dx.x * dy.y - dx.y * dy.x;
    if(abs(determinant) < 0.000001)
        return vec2(0.0);
    return vec2(dy.y * dx.z - dx.y * dy.z,
        dx.x * dy.z - dy.x * dx.z) / determinant;
}

float CompareShadow(sampler2DShadow depthMap, vec2 uv, float referenceDepth,
    vec2 gradient, vec2 offset)
{
    return texture(depthMap,
        vec3(uv + offset, referenceDepth + dot(offset, gradient)));
}

float SampleShadowCascade(sampler2DShadow depthMap, vec3 projected,
    vec2 gradient)
{
    // Reconstruct a continuous 5x5 tent from nine bilinear comparison fetches.
    // Filtering comparison results preserves narrow alpha-cutout occluders;
    // averaging stored depths can erase them as the sampling grid moves.
    float texel = max(uShadowParameters.z, 0.0000001);
    vec2 uv = projected.xy * 0.5 + 0.5;
    vec2 grid = uv / texel - 0.5;
    vec2 fraction = grid - floor(grid);
    vec2 base = (floor(grid) + 0.5) * texel;
    vec3 weightX = vec3(3.0 - 2.0 * fraction.x, 5.0,
        1.0 + 2.0 * fraction.x);
    vec3 weightY = vec3(3.0 - 2.0 * fraction.y, 5.0,
        1.0 + 2.0 * fraction.y);
    vec3 offsetX = vec3(-2.0 + (2.0 - fraction.x) / weightX.x,
        (2.0 + fraction.x) / 5.0, 2.0 + fraction.x / weightX.z);
    vec3 offsetY = vec3(-2.0 + (2.0 - fraction.y) / weightY.x,
        (2.0 + fraction.y) / 5.0, 2.0 + fraction.y / weightY.z);
    float referenceDepth = projected.z - max(uShadowParameters.y, 0.0);
    referenceDepth -= texel * (abs(gradient.x) + abs(gradient.y));
    float visibility = 0.0;
    visibility += weightX.x * weightY.x * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.x, offsetY.x) * texel - uv);
    visibility += weightX.y * weightY.x * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.y, offsetY.x) * texel - uv);
    visibility += weightX.z * weightY.x * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.z, offsetY.x) * texel - uv);
    visibility += weightX.x * weightY.y * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.x, offsetY.y) * texel - uv);
    visibility += weightX.y * weightY.y * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.y, offsetY.y) * texel - uv);
    visibility += weightX.z * weightY.y * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.z, offsetY.y) * texel - uv);
    visibility += weightX.x * weightY.z * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.x, offsetY.z) * texel - uv);
    visibility += weightX.y * weightY.z * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.y, offsetY.z) * texel - uv);
    visibility += weightX.z * weightY.z * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.z, offsetY.z) * texel - uv);
    return visibility / 81.0;
}

float EvaluateDirectionalShadow()
{
    if(uShadowParameters.w < 0.5 || uShadowParameters.x <= 0.0)
        return 1.0;
    vec3 nearPoint = vLightPosition0.xyz / vLightPosition0.w;
    vec3 middlePoint = vLightPosition1.xyz / vLightPosition1.w;
    vec3 farPoint = vLightPosition2.xyz / vLightPosition2.w;
    // Derivatives must be evaluated before divergent cascade branches.
    vec2 nearGradient = ShadowReceiverGradient(nearPoint);
    vec2 middleGradient = ShadowReceiverGradient(middlePoint);
    vec2 farGradient = ShadowReceiverGradient(farPoint);
    float nearCoverage = uShadowCascadeCoverage.x;
    float middleCoverage = uShadowCascadeCoverage.y;
    float farCoverage = uShadowCascadeCoverage.z;
    if(InsideShadowCascade(nearPoint, nearCoverage))
    {
        float visibility = SampleShadowCascade(uShadowMap[0], nearPoint,
            nearGradient);
        float blend = ShadowCascadeBlend(nearPoint, nearCoverage);
        if(blend > 0.0 && InsideShadowCascade(middlePoint, middleCoverage))
            visibility = mix(visibility,
                SampleShadowCascade(uShadowMap[1], middlePoint,
                    middleGradient), blend);
        return visibility;
    }
    if(InsideShadowCascade(middlePoint, middleCoverage))
    {
        float visibility = SampleShadowCascade(uShadowMap[1], middlePoint,
            middleGradient);
        float blend = ShadowCascadeBlend(middlePoint, middleCoverage);
        if(blend > 0.0 && InsideShadowCascade(farPoint, farCoverage))
            visibility = mix(visibility,
                SampleShadowCascade(uShadowMap[2], farPoint, farGradient), blend);
        return visibility;
    }
    if(InsideShadowCascade(farPoint, farCoverage))
        return mix(SampleShadowCascade(uShadowMap[2], farPoint, farGradient), 1.0,
            ShadowCascadeBlend(farPoint, farCoverage));
    return 1.0;
}

vec3 ApplyTextureOperation(float encoded, vec3 textureColor, vec3 currentColor)
{
    int operation = int(encoded + 0.5);
    vec3 result = textureColor * currentColor;
    if(operation == 1) result = textureColor;
    else if(operation == 2) result = currentColor;
    else if(operation == 3) result = textureColor * currentColor * 2.0;
    else if(operation == 4) result = textureColor * currentColor * 4.0;
    else if(operation == 5) result = textureColor + currentColor;
    else if(operation == 6) result = textureColor + currentColor - vec3(0.5);
    else if(operation == 7) result = (textureColor + currentColor - vec3(0.5)) * 2.0;
    else if(operation == 8) result = textureColor - currentColor;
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
    float shadow = EvaluateDirectionalShadow();
    color.rgb *= mix(1.0, shadow, clamp(uShadowParameters.x, 0.0, 1.0));
    if (color.a < uAlphaRef)
    {
        discard;
    }
    color.rgb = mix(color.rgb, uFogColor.rgb, vFogAmount);
    fragmentColor = color;
}
)GLSL";

const char *kSkinnedVertexShaderSource = R"GLSL(
in vec3 aPosition;
in vec4 aNormal;
in float aBoneIndex;
in vec2 aTexCoord0;
in vec2 aTexCoord1;
in vec2 aTexCoord2;
in vec2 aTexCoord3;
in vec2 aTexCoord4;
in vec2 aTexCoord5;
in vec2 aTexCoord6;
in vec2 aTexCoord7;
centroid out vec4 vDiffuse;
centroid out vec3 vSpecular;
centroid out vec2 vTexCoord[8];
out vec2 vTexCoordCenter[8];
out float vFogAmount;
out vec4 vLightPosition0;
out vec4 vLightPosition1;
out vec4 vLightPosition2;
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
vec4 EvaluateObjectLight(vec4 legacyNormal, int boneIndex)
{
    vec4 coefficient = legacyNormal.w > 0.5
        ? uBoneLighting[boneIndex].endpointNormal
        : uBoneLighting[boneIndex].legacyNormal;
    // Both the source normal and the matrix/light coefficients have already
    // been converted from 24.8 fixed point. Restore the one remaining fONE
    // factor used by AddObjectVertex; 65536 would apply that conversion twice
    // and saturate normals facing the light.
    float shade = floor(dot(vec4(legacyNormal.xyz, 1.0), coefficient) * 256.0);
    if(legacyNormal.w > 0.5)
    {
        shade = floor(abs(shade) / 140.0);
        return vec4(110.0 + shade,
            110.0 + floor(shade * 0.93),
            110.0 + floor(shade * 0.84), 255.0);
    }
    shade = trunc(shade / 364.0) + 208.0;
    return vec4(shade, shade, shade, 255.0);
}
void main()
{
    int boneIndex = int(aBoneIndex + 0.5);
    mat4 bone = uBones[boneIndex];
    vec4 worldPosition = bone * vec4(aPosition, 1.0);
    gl_Position = uWorldViewProjection * vec4(worldPosition.xyz, 1.0);
    gl_Position.z = gl_Position.z * 2.0 - gl_Position.w;
    vLightPosition0 = uLightViewProjection[0] * vec4(worldPosition.xyz, 1.0);
    vLightPosition1 = uLightViewProjection[1] * vec4(worldPosition.xyz, 1.0);
    vLightPosition2 = uLightViewProjection[2] * vec4(worldPosition.xyz, 1.0);
    vec4 legacyLight = EvaluateObjectLight(aNormal, boneIndex) + uColorAdjustment;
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

const char *kShadowVertexShaderSource = R"GLSL(
in vec3 aPosition;
in vec2 aTexCoord0;
out vec2 vShadowTexCoord;
void main()
{
    gl_Position = uWorldViewProjection * vec4(aPosition, 1.0);
    gl_Position.z = gl_Position.z * 2.0 - gl_Position.w;
    vShadowTexCoord = aTexCoord0 + uTextureStage[0].xy;
}
)GLSL";

const char *kSkinnedShadowVertexShaderSource = R"GLSL(
in vec3 aPosition;
in float aBoneIndex;
in vec2 aTexCoord0;
out vec2 vShadowTexCoord;
void main()
{
    int boneIndex = int(aBoneIndex + 0.5);
    vec4 worldPosition = uBones[boneIndex] * vec4(aPosition, 1.0);
    gl_Position = uWorldViewProjection * vec4(worldPosition.xyz, 1.0);
    gl_Position.z = gl_Position.z * 2.0 - gl_Position.w;
    vShadowTexCoord = aTexCoord0 + uTextureStage[0].xy;
}
)GLSL";

const char *kShadowFragmentShaderSource = R"GLSL(
uniform sampler2D uShadowAlphaTexture;
in vec2 vShadowTexCoord;
void main()
{
    if(uAlphaRef > 0.0 && texture(uShadowAlphaTexture, vShadowTexCoord).a < uAlphaRef)
        discard;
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

	GLuint CompileShader(GLenum type, const char *source, const char *label,
		const char *additionalInterface = nullptr)
	{
		GLuint shader = glCreateShader(type);
		if(!shader)
			return 0;
		const char *sources[] = {
			kShaderVersion,
			kStageConstantsSource,
			additionalInterface ? additionalInterface : "",
			source
		};
		glShaderSource(shader, static_cast<GLsizei>(sizeof(sources) / sizeof(sources[0])), sources, 0);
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
	GLuint LinkProgram(const char *vsSource, const char *fsSource, const char *label,
		const char *const *attributes, const char *vertexInterface = nullptr)
	{
		GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, vsSource, label, vertexInterface);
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

	GLuint LinkShadowProgram(const char *vsSource, const char *label, bool skinned)
	{
		GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, vsSource, label,
			skinned ? kActorInterfaceSource : nullptr);
		GLuint fragmentShader = CompileShader(GL_FRAGMENT_SHADER,
			kShadowFragmentShaderSource, label);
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
		glBindAttribLocation(program, Priston::Render::OpenGLVertexAttribute::WorldPosition,
			"aPosition");
		glBindAttribLocation(program, skinned
			? Priston::Render::OpenGLVertexAttribute::SkinnedTexCoord
			: Priston::Render::OpenGLVertexAttribute::WorldTexCoord, "aTexCoord0");
		if(skinned)
			glBindAttribLocation(program,
				Priston::Render::OpenGLVertexAttribute::SkinnedBoneIndex, "aBoneIndex");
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

	bool BindUniformBlock(GLuint program, const char *programLabel,
		const char *blockName, GLuint binding, GLint expectedSize)
	{
		const GLuint block = glGetUniformBlockIndex(program, blockName);
		if(block == GL_INVALID_INDEX)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL %s shader is missing uniform block %s", programLabel, blockName);
			return false;
		}

		GLint compiledSize = 0;
		glGetActiveUniformBlockiv(program, block, GL_UNIFORM_BLOCK_DATA_SIZE, &compiledSize);
		if(compiledSize != expectedSize)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL %s block %s has %d bytes; renderer contract requires %d",
				programLabel, blockName, compiledSize, expectedSize);
			return false;
		}

		glUniformBlockBinding(program, block, binding);
		return true;
	}

	void SetBlendState(Priston::Render::BlendMode blendMode)
	{
		using Priston::Render::BlendMode;
		switch(blendMode)
		{
		case BlendMode::Opaque:
			glDisable(GL_BLEND);
			glBlendFunc(GL_ONE, GL_ZERO);
			break;
		case BlendMode::Color:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR);
			break;
		case BlendMode::Shadow:
			glEnable(GL_BLEND);
			glBlendFunc(GL_ZERO, GL_SRC_COLOR);
			break;
		case BlendMode::Additive:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			break;
		case BlendMode::AdditiveColor:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_COLOR, GL_ONE);
			break;
		case BlendMode::InverseShadow:
			glEnable(GL_BLEND);
			glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR);
			break;
		case BlendMode::Alpha:
		case BlendMode::Count:
		default:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			break;
		}
	}

	bool BindMaterialTextureStages(const Priston::Render::MeshBatch &batch, DWORD renderTime,
		const Priston::Render::OpenGLBatchTextureSet *textures,
		Priston::Render::StageShaderConstants *constants, GLuint *boundTextures,
		Priston::Render::DrawStatistics *statistics, int opacityStage = -1)
	{
		using namespace Priston::Render;
		if(!textures || !constants)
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
			const GLuint textureId = enabled[stage] ? textures->stages[stage] : 0;
			if(!boundTextures || boundTextures[stage] != textureId)
			{
				glActiveTexture(GL_TEXTURE0 + stage);
				glBindTexture(GL_TEXTURE_2D, textureId);
				if(boundTextures)
					boundTextures[stage] = textureId;
				if(statistics)
					++statistics->textureBindings;
			}
			float uOffset = 0.0f;
			float vOffset = 0.0f;
			if(enabled[stage])
				BatchTextureOffset(batch, stage, renderTime, &uOffset, &vOffset);
			const TextureOperation operation = opacityStage >= 0 ? TextureOperation::Modulate
				: batch.descriptor.textureOperation[stage];
			constants->textureStages[stage][0] = uOffset;
			constants->textureStages[stage][1] = vOffset;
			constants->textureStages[stage][2] = enabled[stage] ? 1.0f : 0.0f;
			constants->textureStages[stage][3] = enabled[stage]
				? static_cast<float>(static_cast<unsigned int>(operation)) : 0.0f;
		}
		glActiveTexture(GL_TEXTURE0);
		return true;
	}

	void UploadUniformBuffer(GLuint buffer, const void *data, GLsizeiptr size,
		Priston::Render::DrawStatistics *statistics, bool actorPalette = false)
	{
		glBindBuffer(GL_UNIFORM_BUFFER, buffer);
		glBufferSubData(GL_UNIFORM_BUFFER, 0, size, data);
		if(!statistics)
			return;
		if(actorPalette)
		{
			++statistics->actorPaletteUpdates;
			statistics->actorPaletteBytes += static_cast<std::uint64_t>(size);
		}
		else
		{
			++statistics->constantBufferUpdates;
			statistics->constantBufferBytes += static_cast<std::uint64_t>(size);
		}
	}
}

namespace Priston
{
namespace Render
{
		OpenGLStageRenderer::OpenGLStageRenderer() :
			program_(0),
			stageConstantsBuffer_(0),
			bonePaletteBuffer_(0),
			actorLightingBuffer_(0),
			shadowProgram_(0),
			skinnedShadowProgram_(0),
			skinnedProgram_(0)
		{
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
			return false;

		// Actors share the material fragment shader and add the bone transform and
		// compact directional-light palettes.
		const char *skinnedAttribs[] = {"aPosition", "aNormal", "aBoneIndex", "aTexCoord0", "aTexCoord1",
			"aTexCoord2", "aTexCoord3", "aTexCoord4", "aTexCoord5", "aTexCoord6", "aTexCoord7", 0};
		skinnedProgram_ = LinkProgram(kSkinnedVertexShaderSource, kFragmentShaderSource,
			"skinned", skinnedAttribs, kActorInterfaceSource);
		if(!skinnedProgram_)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL stage initialization failed: actor shader is unavailable");
			Shutdown();
			return false;
		}
		shadowProgram_ = LinkShadowProgram(kShadowVertexShaderSource,
			"stage shadow", false);
		skinnedShadowProgram_ = LinkShadowProgram(kSkinnedShadowVertexShaderSource,
			"skinned shadow", true);
		if(!shadowProgram_ || !skinnedShadowProgram_)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL shadow shader initialization failed");
			Shutdown();
			return false;
		}

		GLint maxUniformBlockSize = 0;
		glGetIntegerv(GL_MAX_UNIFORM_BLOCK_SIZE, &maxUniformBlockSize);
		if(maxUniformBlockSize < static_cast<GLint>(sizeof(StageShaderConstants)) ||
			maxUniformBlockSize < static_cast<GLint>(kBonePaletteBytes) ||
			maxUniformBlockSize < static_cast<GLint>(kActorLightingBytes))
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL uniform blocks support %d bytes; stage=%u, bone palette=%u and actor lighting=%u are required",
				maxUniformBlockSize, static_cast<unsigned int>(sizeof(StageShaderConstants)),
				static_cast<unsigned int>(kBonePaletteBytes),
				static_cast<unsigned int>(kActorLightingBytes));
			Shutdown();
			return false;
		}

		if(!BindUniformBlock(program_, "stage", "StageConstants", kStageConstantsBinding,
			static_cast<GLint>(sizeof(StageShaderConstants))) ||
			!BindUniformBlock(skinnedProgram_, "skinned", "StageConstants", kStageConstantsBinding,
				static_cast<GLint>(sizeof(StageShaderConstants))) ||
			!BindUniformBlock(skinnedProgram_, "skinned", "BonePalette", kBonePaletteBinding,
				static_cast<GLint>(kBonePaletteBytes)) ||
			!BindUniformBlock(skinnedProgram_, "skinned", "ActorLighting", kActorLightingBinding,
				static_cast<GLint>(kActorLightingBytes)) ||
			!BindUniformBlock(shadowProgram_, "stage shadow", "StageConstants",
				kStageConstantsBinding, static_cast<GLint>(sizeof(StageShaderConstants))) ||
			!BindUniformBlock(skinnedShadowProgram_, "skinned shadow", "StageConstants",
				kStageConstantsBinding, static_cast<GLint>(sizeof(StageShaderConstants))) ||
			!BindUniformBlock(skinnedShadowProgram_, "skinned shadow", "BonePalette",
				kBonePaletteBinding, static_cast<GLint>(kBonePaletteBytes)))
		{
			Shutdown();
			return false;
		}

		bool completeInterface =
			glGetAttribLocation(program_, "aPosition") == static_cast<GLint>(OpenGLVertexAttribute::WorldPosition) &&
			glGetAttribLocation(program_, "aLight") == static_cast<GLint>(OpenGLVertexAttribute::WorldLight) &&
			glGetAttribLocation(skinnedProgram_, "aPosition") == static_cast<GLint>(OpenGLVertexAttribute::SkinnedPosition) &&
			glGetAttribLocation(skinnedProgram_, "aNormal") == static_cast<GLint>(OpenGLVertexAttribute::SkinnedNormal) &&
			glGetAttribLocation(skinnedProgram_, "aBoneIndex") == static_cast<GLint>(OpenGLVertexAttribute::SkinnedBoneIndex);
		GLint stageSamplers[kMaxMaterialTextureStages] = {};
		GLint skinnedSamplers[kMaxMaterialTextureStages] = {};
		GLint stageShadowSamplers[kDirectionalShadowCascadeCount] = {};
		GLint skinnedShadowSamplers[kDirectionalShadowCascadeCount] = {};
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			char name[32];
			snprintf(name, sizeof(name), "aTexCoord%u", stage);
			const GLint texCoordAttribute = glGetAttribLocation(program_, name);
			const GLint skinnedTexCoordAttribute = glGetAttribLocation(skinnedProgram_, name);
			snprintf(name, sizeof(name), "uTexture[%u]", stage);
			stageSamplers[stage] = glGetUniformLocation(program_, name);
			skinnedSamplers[stage] = glGetUniformLocation(skinnedProgram_, name);
			completeInterface = completeInterface &&
				texCoordAttribute == static_cast<GLint>(OpenGLVertexAttribute::WorldTexCoord + stage) &&
				skinnedTexCoordAttribute == static_cast<GLint>(OpenGLVertexAttribute::SkinnedTexCoord + stage) &&
				stageSamplers[stage] >= 0 && skinnedSamplers[stage] >= 0;
		}
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
		{
			char name[32];
			snprintf(name, sizeof(name), "uShadowMap[%u]", cascade);
			stageShadowSamplers[cascade] = glGetUniformLocation(program_, name);
			skinnedShadowSamplers[cascade] = glGetUniformLocation(skinnedProgram_, name);
			completeInterface = completeInterface && stageShadowSamplers[cascade] >= 0 &&
				skinnedShadowSamplers[cascade] >= 0;
		}
		const GLint shadowAlphaSampler = glGetUniformLocation(shadowProgram_,
			"uShadowAlphaTexture");
		const GLint skinnedShadowAlphaSampler = glGetUniformLocation(skinnedShadowProgram_,
			"uShadowAlphaTexture");
		completeInterface = completeInterface && shadowAlphaSampler >= 0 &&
			skinnedShadowAlphaSampler >= 0;
		if(!completeInterface)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL stage/actor shader interface is incomplete");
			Shutdown();
			return false;
		}
		glUseProgram(program_);
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			glUniform1i(stageSamplers[stage], static_cast<GLint>(stage));
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			glUniform1i(stageShadowSamplers[cascade], static_cast<GLint>(8 + cascade));
		glUseProgram(skinnedProgram_);
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			glUniform1i(skinnedSamplers[stage], static_cast<GLint>(stage));
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			glUniform1i(skinnedShadowSamplers[cascade], static_cast<GLint>(8 + cascade));
		glUseProgram(shadowProgram_);
		glUniform1i(shadowAlphaSampler, 0);
		glUseProgram(skinnedShadowProgram_);
		glUniform1i(skinnedShadowAlphaSampler, 0);
		glUseProgram(0);

		while(glGetError() != GL_NO_ERROR) {}
		glGenBuffers(1, &stageConstantsBuffer_);
		glBindBuffer(GL_UNIFORM_BUFFER, stageConstantsBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, sizeof(StageShaderConstants), nullptr, GL_STREAM_DRAW);
		glGenBuffers(1, &bonePaletteBuffer_);
		glBindBuffer(GL_UNIFORM_BUFFER, bonePaletteBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, kBonePaletteBytes, nullptr, GL_STREAM_DRAW);
		glGenBuffers(1, &actorLightingBuffer_);
		glBindBuffer(GL_UNIFORM_BUFFER, actorLightingBuffer_);
		glBufferData(GL_UNIFORM_BUFFER, kActorLightingBytes, nullptr, GL_STREAM_DRAW);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		const GLenum bufferError = glGetError();
		if(!stageConstantsBuffer_ || !bonePaletteBuffer_ || !actorLightingBuffer_ ||
			bufferError != GL_NO_ERROR)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL uniform-buffer allocation failed: 0x%04X", bufferError);
			Shutdown();
			return false;
		}

		Log::getInstance()->output(LOG_DEBUG,
			"OpenGL uniform blocks: driverMax=%d stage=%u bonePalette=%u actorLighting=%u bones=%u",
			maxUniformBlockSize, static_cast<unsigned int>(sizeof(StageShaderConstants)),
			static_cast<unsigned int>(kBonePaletteBytes),
			static_cast<unsigned int>(kActorLightingBytes), kMaxSkinningBones);
		return true;
	}

	void OpenGLStageRenderer::Shutdown()
	{
		if(stageConstantsBuffer_)
			glDeleteBuffers(1, &stageConstantsBuffer_);
		stageConstantsBuffer_ = 0;
		if(bonePaletteBuffer_)
			glDeleteBuffers(1, &bonePaletteBuffer_);
		bonePaletteBuffer_ = 0;
		if(actorLightingBuffer_)
			glDeleteBuffers(1, &actorLightingBuffer_);
		actorLightingBuffer_ = 0;
		if(shadowProgram_)
			glDeleteProgram(shadowProgram_);
		shadowProgram_ = 0;
		if(skinnedShadowProgram_)
			glDeleteProgram(skinnedShadowProgram_);
		skinnedShadowProgram_ = 0;
		for(GLuint &texture : shadowTextures_)
			texture = 0;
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

	void OpenGLStageRenderer::Draw(OpenGLRenderBackend *context, const OpenGLMesh &mesh,
		const StageShaderConstants &constants, const FramePointLights &frameLights,
		DWORD renderTime,
		bool depthWriteEnabled,
		const std::vector<OpenGLBatchTextureSet> *batchTextures)
	{
		if (mesh.Empty())
		{
			return;
		}

		if (!program_ || !stageConstantsBuffer_ || !mesh.HasGpuBuffers())
		{
			return;
		}

		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glUseProgram(program_);
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
		{
			glActiveTexture(GL_TEXTURE0 + 8 + cascade);
			glBindTexture(GL_TEXTURE_2D, shadowTextures_[cascade]);
		}
		glActiveTexture(GL_TEXTURE0);
		glBindBufferBase(GL_UNIFORM_BUFFER, kStageConstantsBinding, stageConstantsBuffer_);
		glFrontFace(GL_CCW);
		glCullFace(GL_BACK);

		glBindVertexArray(mesh.VertexArray());

		const std::vector<MeshBatch> &batches = mesh.Batches();
		if (batches.empty())
		{
			StageShaderConstants drawConstants = constants;
			statistics_.pointLightsSelected += SelectBatchPointLights(
				frameLights, nullptr, nullptr, &drawConstants);
			drawConstants.alphaRef = 0.0f;
			memset(drawConstants.textureStages, 0, sizeof(drawConstants.textureStages));
			UploadUniformBuffer(stageConstantsBuffer_, &drawConstants, sizeof(drawConstants), &statistics_);
			glDepthMask(depthWriteEnabled ? GL_TRUE : GL_FALSE);
			SetBlendState(BlendMode::Opaque);
			const void *indexOffset = nullptr;
			++statistics_.submittedDraws;
			statistics_.submittedTriangles += mesh.IndexCount() / 3;
			glDrawElements(GL_TRIANGLES, (GLsizei)mesh.IndexCount(), GL_UNSIGNED_INT, indexOffset);
			glBindVertexArray(context ? context->DefaultVertexArray() : 0);
			glBindBuffer(GL_UNIFORM_BUFFER, 0);
			glUseProgram(0);
			return;
		}

		GLuint boundTextures[kMaxMaterialTextureStages];
		for(GLuint &texture : boundTextures)
			texture = ~GLuint(0);
		BlendMode lastBlendMode = BlendMode::Count;
		int lastDepthWrite = -1;
		CullMode lastCullMode = static_cast<CullMode>(~0u);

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
				const bool latePass = BatchUsesLatePass(batch);
				const bool renderLatter = BatchUsesRenderLatter(batch);
				if(latePass != reverse || renderLatter != (pass >= 2))
					continue;

				const OpenGLBatchTextureSet *textures = batchTextures && i < batchTextures->size()
					? &(*batchTextures)[i] : nullptr;
				const smTEXTUREHANDLE *texture = ResolveBatchTexture(batch, renderTime, 0);

				// Texture-bearing legacy materials must not turn into opaque vertex-
				// coloured geometry when their image is absent or fails to decode.
				if (!texture || !textures || !textures->stages[0])
					continue;

				bool alphaTest = BatchUsesAlphaTest(batch, texture);
				if (!VisibleBatch(batch, constants))
				{
					continue;
				}
				StageShaderConstants drawConstants = constants;
				statistics_.pointLightsTested += std::min(frameLights.count, kMaxFramePointLights);
				statistics_.pointLightsSelected += SelectBatchPointLights(
					frameLights, &batch, nullptr, &drawConstants);
				drawConstants.alphaRef = alphaTest ? constants.alphaRef : 0.0f;
				if(!BindMaterialTextureStages(batch, renderTime, textures, &drawConstants,
					boundTextures, &statistics_))
					continue;
				UploadUniformBuffer(stageConstantsBuffer_, &drawConstants, sizeof(drawConstants), &statistics_);

				const BlendMode blendMode = BatchBlendMode(batch);
				if(blendMode != lastBlendMode)
				{
					SetBlendState(blendMode);
					lastBlendMode = blendMode;
					++statistics_.pipelineStateChanges;
				}
				const int depthWrite = depthWriteEnabled && BatchWritesDepth(batch) ? 1 : 0;
				if(depthWrite != lastDepthWrite)
				{
					glDepthMask(depthWrite ? GL_TRUE : GL_FALSE);
					lastDepthWrite = depthWrite;
					++statistics_.pipelineStateChanges;
				}
				if(batch.descriptor.cullMode != lastCullMode)
				{
					if(batch.descriptor.cullMode == CullMode::None)
						glDisable(GL_CULL_FACE);
					else
						glEnable(GL_CULL_FACE);
					lastCullMode = batch.descriptor.cullMode;
					++statistics_.pipelineStateChanges;
				}

				const void *indexOffset = reinterpret_cast<const void *>(static_cast<size_t>(batch.firstIndex) * sizeof(unsigned int));
				++statistics_.submittedDraws;
				statistics_.submittedTriangles += batch.indexCount / 3;
				glDrawElements(GL_TRIANGLES, (GLsizei)batch.indexCount, GL_UNSIGNED_INT, indexOffset);

				const int opacityStage = BatchSecondaryOpacityStage(batch);
				if(opacityStage >= 0 && BindMaterialTextureStages(batch, renderTime, textures,
					&drawConstants, boundTextures, &statistics_, opacityStage))
				{
					if(lastBlendMode != BlendMode::Alpha)
					{
						SetBlendState(BlendMode::Alpha);
						lastBlendMode = BlendMode::Alpha;
						++statistics_.pipelineStateChanges;
					}
					UploadUniformBuffer(stageConstantsBuffer_, &drawConstants, sizeof(drawConstants), &statistics_);
					++statistics_.submittedDraws;
					statistics_.submittedTriangles += batch.indexCount / 3;
					glDrawElements(GL_TRIANGLES, (GLsizei)batch.indexCount, GL_UNSIGNED_INT, indexOffset);
				}
			}
		}

		glDepthMask(GL_TRUE);
		glDisable(GL_CULL_FACE);
		glBindVertexArray(context ? context->DefaultVertexArray() : 0);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		glUseProgram(0);
	}

	void OpenGLStageRenderer::DrawSkinned(
		OpenGLRenderBackend *context,
		GLuint vertexArray,
		const std::vector<MeshBatch> &batches,
		const float *palette,
		const ActorBoneLighting *boneLighting,
		int boneCount,
		const StageShaderConstants &constants,
		const FramePointLights &frameLights,
		const float worldAnchor[3],
		DWORD renderTime,
		bool depthWriteEnabled,
		const std::vector<OpenGLBatchTextureSet> *batchTextures)
	{
		if(!skinnedProgram_ || !stageConstantsBuffer_ || !bonePaletteBuffer_ ||
			!actorLightingBuffer_ || !vertexArray || batches.empty() ||
			!palette || !boneLighting || boneCount <= 0)
			return;

		if(boneCount > static_cast<int>(kMaxSkinningBones))
			boneCount = static_cast<int>(kMaxSkinningBones);

		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glUseProgram(skinnedProgram_);
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
		{
			glActiveTexture(GL_TEXTURE0 + 8 + cascade);
			glBindTexture(GL_TEXTURE_2D, shadowTextures_[cascade]);
		}
		glActiveTexture(GL_TEXTURE0);
		UploadUniformBuffer(bonePaletteBuffer_, palette,
			static_cast<GLsizeiptr>(boneCount * 16 * sizeof(float)), &statistics_, true);
		UploadUniformBuffer(actorLightingBuffer_, boneLighting,
			static_cast<GLsizeiptr>(boneCount * sizeof(ActorBoneLighting)), &statistics_, true);
		glBindBufferBase(GL_UNIFORM_BUFFER, kStageConstantsBinding, stageConstantsBuffer_);
		glBindBufferBase(GL_UNIFORM_BUFFER, kBonePaletteBinding, bonePaletteBuffer_);
		glBindBufferBase(GL_UNIFORM_BUFFER, kActorLightingBinding, actorLightingBuffer_);
		StageShaderConstants actorConstants = constants;
		statistics_.pointLightsTested += std::min(frameLights.count, kMaxFramePointLights);
		statistics_.pointLightsSelected += SelectBatchPointLights(
			frameLights, nullptr, worldAnchor, &actorConstants);
		glFrontFace(GL_CCW);
		glCullFace(GL_BACK);

		glBindVertexArray(vertexArray);

		GLuint boundTextures[kMaxMaterialTextureStages];
		for(GLuint &texture : boundTextures)
			texture = ~GLuint(0);
		BlendMode lastBlendMode = BlendMode::Count;
		int lastDepthWrite = -1;
		CullMode lastCullMode = static_cast<CullMode>(~0u);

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
				const bool latePass = BatchUsesLatePass(batch);
				const bool renderLatter = BatchUsesRenderLatter(batch);
				if(latePass != reverse || renderLatter != (pass >= 2))
					continue;

				const OpenGLBatchTextureSet *textures = batchTextures && i < batchTextures->size()
					? &(*batchTextures)[i] : nullptr;
				const smTEXTUREHANDLE *texture = ResolveBatchTexture(batch, renderTime, 0);

				if(!texture || !textures || !textures->stages[0])
					continue;

				bool alphaTest = BatchUsesAlphaTest(batch, texture);
				if (!VisibleBatch(batch, constants))
				{
					continue;
				}

				StageShaderConstants drawConstants = actorConstants;
				drawConstants.alphaRef = alphaTest ? constants.alphaRef : 0.0f;
				if(!BindMaterialTextureStages(batch, renderTime, textures, &drawConstants,
					boundTextures, &statistics_))
					continue;
				UploadUniformBuffer(stageConstantsBuffer_, &drawConstants, sizeof(drawConstants), &statistics_);

				const BlendMode blendMode = BatchBlendMode(batch);
				if(blendMode != lastBlendMode)
				{
					SetBlendState(blendMode);
					lastBlendMode = blendMode;
					++statistics_.pipelineStateChanges;
				}
				const int depthWrite = depthWriteEnabled && BatchWritesDepth(batch) ? 1 : 0;
				if(depthWrite != lastDepthWrite)
				{
					glDepthMask(depthWrite ? GL_TRUE : GL_FALSE);
					lastDepthWrite = depthWrite;
					++statistics_.pipelineStateChanges;
				}
				if(batch.descriptor.cullMode != lastCullMode)
				{
					if(batch.descriptor.cullMode == CullMode::None)
						glDisable(GL_CULL_FACE);
					else
						glEnable(GL_CULL_FACE);
					lastCullMode = batch.descriptor.cullMode;
					++statistics_.pipelineStateChanges;
				}

				const void *indexOffset = (const void *)((size_t)batch.firstIndex * sizeof(unsigned int));
				++statistics_.submittedDraws;
				statistics_.submittedTriangles += batch.indexCount / 3;
				glDrawElements(GL_TRIANGLES, (GLsizei)batch.indexCount, GL_UNSIGNED_INT, indexOffset);

				const int opacityStage = BatchSecondaryOpacityStage(batch);
				if(opacityStage >= 0 && BindMaterialTextureStages(batch, renderTime, textures,
					&drawConstants, boundTextures, &statistics_, opacityStage))
				{
					if(lastBlendMode != BlendMode::Alpha)
					{
						SetBlendState(BlendMode::Alpha);
						lastBlendMode = BlendMode::Alpha;
						++statistics_.pipelineStateChanges;
					}
					UploadUniformBuffer(stageConstantsBuffer_, &drawConstants, sizeof(drawConstants), &statistics_);
					++statistics_.submittedDraws;
					statistics_.submittedTriangles += batch.indexCount / 3;
					glDrawElements(GL_TRIANGLES, (GLsizei)batch.indexCount, GL_UNSIGNED_INT, indexOffset);
				}
			}
		}

		glDepthMask(GL_TRUE);
		glDisable(GL_CULL_FACE);
		glBindVertexArray(context ? context->DefaultVertexArray() : 0);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		glUseProgram(0);
	}

	void OpenGLStageRenderer::SetShadowTextures(const GLuint *textures)
	{
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			shadowTextures_[cascade] = textures ? textures[cascade] : 0;
	}

	void OpenGLStageRenderer::DrawShadow(const OpenGLMesh &mesh,
		const StageShaderConstants &constants, DWORD renderTime,
		const std::vector<OpenGLBatchTextureSet> *batchTextures)
	{
		if(!shadowProgram_ || !stageConstantsBuffer_ || mesh.Empty())
			return;

		glUseProgram(shadowProgram_);
		glBindBufferBase(GL_UNIFORM_BUFFER, kStageConstantsBinding, stageConstantsBuffer_);
		glBindVertexArray(mesh.VertexArray());
		glDisable(GL_BLEND);
		glDisable(GL_CULL_FACE);
		glEnable(GL_DEPTH_TEST);
		glDepthMask(GL_TRUE);
		glEnable(GL_POLYGON_OFFSET_FILL);
		glPolygonOffset(1.0f, 1.0f);
		GLuint boundTexture = ~GLuint(0);

		const std::vector<MeshBatch> &batches = mesh.Batches();
		if(batches.empty())
		{
			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = 0.0f;
			UploadUniformBuffer(stageConstantsBuffer_, &drawConstants,
				sizeof(drawConstants), &statistics_);
			glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh.IndexCount()),
				GL_UNSIGNED_INT, nullptr);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += mesh.IndexCount() / 3;
			glDisable(GL_POLYGON_OFFSET_FILL);
			glBindVertexArray(0);
			glBindBuffer(GL_UNIFORM_BUFFER, 0);
			glUseProgram(0);
			return;
		}
		unsigned int opaqueFirst = 0;
		unsigned int opaqueCount = 0;
		auto flushOpaque = [&]()
		{
			if(!opaqueCount)
				return;
			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = 0.0f;
			UploadUniformBuffer(stageConstantsBuffer_, &drawConstants,
				sizeof(drawConstants), &statistics_);
			const void *offset = reinterpret_cast<const void *>(
				static_cast<std::size_t>(opaqueFirst) * sizeof(unsigned int));
			glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(opaqueCount),
				GL_UNSIGNED_INT, offset);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += opaqueCount / 3;
			opaqueCount = 0;
		};
		for(std::size_t index = 0; index < batches.size(); ++index)
		{
			const MeshBatch &batch = batches[index];
			if(!batch.indexCount || !BatchWritesDepth(batch) ||
				!BatchIntersectsClip(batch, constants.worldViewProjection, true))
				continue;

			const smTEXTUREHANDLE *baseTexture = ResolveBatchTexture(batch, renderTime, 0);
			const OpenGLBatchTextureSet *textures = batchTextures && index < batchTextures->size()
				? &(*batchTextures)[index] : nullptr;
			if(!baseTexture || !textures || !textures->stages[0])
				continue;
			const bool alphaTest = BatchUsesAlphaTest(batch, baseTexture);
			if(!alphaTest)
			{
				if(opaqueCount && opaqueFirst + opaqueCount != batch.firstIndex)
					flushOpaque();
				if(!opaqueCount)
					opaqueFirst = batch.firstIndex;
				opaqueCount += batch.indexCount;
				continue;
			}
			flushOpaque();
			const int opacityStage = BatchSecondaryOpacityStage(batch);
			const unsigned int alphaStage = opacityStage >= 0
				? static_cast<unsigned int>(opacityStage) : 0u;
			const GLuint alphaTexture = alphaTest && textures
				? textures->stages[alphaStage] : 0;
			if(alphaTest && !alphaTexture)
				continue;

			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = alphaTest
				? std::max(constants.alphaRef, kShadowAlphaReference) : 0.0f;
			BatchTextureOffset(batch, alphaStage, renderTime,
				&drawConstants.textureStages[0][0], &drawConstants.textureStages[0][1]);
			UploadUniformBuffer(stageConstantsBuffer_, &drawConstants,
				sizeof(drawConstants), &statistics_);
			if(boundTexture != alphaTexture)
			{
				glActiveTexture(GL_TEXTURE0);
				glBindTexture(GL_TEXTURE_2D, alphaTexture);
				boundTexture = alphaTexture;
			}

			const void *offset = reinterpret_cast<const void *>(
				static_cast<std::size_t>(batch.firstIndex) * sizeof(unsigned int));
			glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(batch.indexCount),
				GL_UNSIGNED_INT, offset);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += batch.indexCount / 3;
		}
		flushOpaque();

		glDisable(GL_POLYGON_OFFSET_FILL);
		glBindVertexArray(0);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		glUseProgram(0);
	}

	void OpenGLStageRenderer::DrawSkinnedShadow(GLuint vertexArray,
		const std::vector<MeshBatch> &batches, const float *palette, int boneCount,
		const StageShaderConstants &constants, DWORD renderTime,
		const std::vector<OpenGLBatchTextureSet> *batchTextures)
	{
		if(!skinnedShadowProgram_ || !stageConstantsBuffer_ || !bonePaletteBuffer_ ||
			!vertexArray || !palette || boneCount <= 0 || batches.empty())
			return;
		boneCount = std::min(boneCount, static_cast<int>(kMaxSkinningBones));

		glUseProgram(skinnedShadowProgram_);
		UploadUniformBuffer(bonePaletteBuffer_, palette,
			static_cast<GLsizeiptr>(boneCount * 16 * sizeof(float)), &statistics_, true);
		glBindBufferBase(GL_UNIFORM_BUFFER, kStageConstantsBinding, stageConstantsBuffer_);
		glBindBufferBase(GL_UNIFORM_BUFFER, kBonePaletteBinding, bonePaletteBuffer_);
		glBindVertexArray(vertexArray);
		glDisable(GL_BLEND);
		glDisable(GL_CULL_FACE);
		glEnable(GL_DEPTH_TEST);
		glDepthMask(GL_TRUE);
		glEnable(GL_POLYGON_OFFSET_FILL);
		glPolygonOffset(1.0f, 1.0f);
		GLuint boundTexture = ~GLuint(0);

		unsigned int opaqueFirst = 0;
		unsigned int opaqueCount = 0;
		auto flushOpaque = [&]()
		{
			if(!opaqueCount)
				return;
			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = 0.0f;
			UploadUniformBuffer(stageConstantsBuffer_, &drawConstants,
				sizeof(drawConstants), &statistics_);
			const void *offset = reinterpret_cast<const void *>(
				static_cast<std::size_t>(opaqueFirst) * sizeof(unsigned int));
			glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(opaqueCount),
				GL_UNSIGNED_INT, offset);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += opaqueCount / 3;
			opaqueCount = 0;
		};
		for(std::size_t index = 0; index < batches.size(); ++index)
		{
			const MeshBatch &batch = batches[index];
			if(!batch.indexCount || !BatchWritesDepth(batch))
				continue;
			const smTEXTUREHANDLE *baseTexture = ResolveBatchTexture(batch, renderTime, 0);
			const OpenGLBatchTextureSet *textures = batchTextures && index < batchTextures->size()
				? &(*batchTextures)[index] : nullptr;
			if(!baseTexture || !textures || !textures->stages[0])
				continue;
			const bool alphaTest = BatchUsesAlphaTest(batch, baseTexture);
			if(!alphaTest)
			{
				if(opaqueCount && opaqueFirst + opaqueCount != batch.firstIndex)
					flushOpaque();
				if(!opaqueCount)
					opaqueFirst = batch.firstIndex;
				opaqueCount += batch.indexCount;
				continue;
			}
			flushOpaque();
			const int opacityStage = BatchSecondaryOpacityStage(batch);
			const unsigned int alphaStage = opacityStage >= 0
				? static_cast<unsigned int>(opacityStage) : 0u;
			const GLuint alphaTexture = alphaTest && textures
				? textures->stages[alphaStage] : 0;
			if(alphaTest && !alphaTexture)
				continue;

			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = alphaTest
				? std::max(constants.alphaRef, kShadowAlphaReference) : 0.0f;
			BatchTextureOffset(batch, alphaStage, renderTime,
				&drawConstants.textureStages[0][0], &drawConstants.textureStages[0][1]);
			UploadUniformBuffer(stageConstantsBuffer_, &drawConstants,
				sizeof(drawConstants), &statistics_);
			if(boundTexture != alphaTexture)
			{
				glActiveTexture(GL_TEXTURE0);
				glBindTexture(GL_TEXTURE_2D, alphaTexture);
				boundTexture = alphaTexture;
			}

			const void *offset = reinterpret_cast<const void *>(
				static_cast<std::size_t>(batch.firstIndex) * sizeof(unsigned int));
			glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(batch.indexCount),
				GL_UNSIGNED_INT, offset);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += batch.indexCount / 3;
		}
		flushOpaque();

		glDisable(GL_POLYGON_OFFSET_FILL);
		glBindVertexArray(0);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
		glUseProgram(0);
	}

}
}
