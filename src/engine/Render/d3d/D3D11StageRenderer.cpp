#include "Render/d3d/D3D11StageRenderer.h"

#include <cstddef>
#include <d3dcompiler.h>
#include <string.h>

#include "Log/Log.h"

namespace
{
	constexpr float kShadowAlphaReference = 60.0f / 255.0f;
	// The constant-buffer layout mirrors StageShaderConstants exactly. smLib3d
	// supplies vertex colour, while this shader preserves the fixed-function
	// texture modulation and signed Color_R/G/B/A adjustment.
const char *kStageShaderSource = R"HLSL(
Texture2D stageTexture0 : register(t0);
Texture2D stageTexture1 : register(t1);
Texture2D stageTexture2 : register(t2);
Texture2D stageTexture3 : register(t3);
Texture2D stageTexture4 : register(t4);
Texture2D stageTexture5 : register(t5);
Texture2D stageTexture6 : register(t6);
Texture2D stageTexture7 : register(t7);
Texture2D<float> shadowMap0 : register(t8);
Texture2D<float> shadowMap1 : register(t9);
Texture2D<float> shadowMap2 : register(t10);
SamplerState stageSampler : register(s0);
SamplerComparisonState shadowSampler : register(s1);
cbuffer StageConstants : register(b0)
{
    float4x4 worldViewProjection;
    float4 colorAdjustment;
    float4 fogColor;
    float4 fogParameters;
    float4 colorClipParameters;
    float4 colorClipTarget;
    float alphaRef;
    float3 padding;
    float4 textureStages[8];
    float4 pointLightPositionRange[8];
    float4 pointLightColor[8];
    float4 pointLightParameters;
    float4x4 lightViewProjection[3];
    float4 shadowParameters;
    float4 shadowCascadeCoverage;
};
struct VSInput
{
    float3 position : POSITION;
    int4 light : COLOR0;
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
    float2 uv2 : TEXCOORD2;
    float2 uv3 : TEXCOORD3;
    float2 uv4 : TEXCOORD4;
    float2 uv5 : TEXCOORD5;
    float2 uv6 : TEXCOORD6;
    float2 uv7 : TEXCOORD7;
};
struct VSOutput
{
    float4 position : SV_POSITION;
    float4 diffuse : COLOR0;
    float3 specular : COLOR1;
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
    float2 uv2 : TEXCOORD2;
    float2 uv3 : TEXCOORD3;
    float2 uv4 : TEXCOORD4;
    float2 uv5 : TEXCOORD5;
    float2 uv6 : TEXCOORD6;
    float2 uv7 : TEXCOORD7;
    float fogAmount : TEXCOORD8;
    float4 lightPosition0 : TEXCOORD9;
    float4 lightPosition1 : TEXCOORD10;
    float4 lightPosition2 : TEXCOORD11;
};
float4 EvaluatePointLights(float3 worldPosition)
{
    float4 contribution = 0.0f;
    int lightCount = (int)(pointLightParameters.x + 0.5f);
    for(int lightIndex = 0; lightIndex < 8; ++lightIndex)
    {
        if(lightIndex >= lightCount)
            break;
        float3 offset = worldPosition - pointLightPositionRange[lightIndex].xyz;
        float range = pointLightPositionRange[lightIndex].w;
        float attenuation = max(1.0f - dot(offset, offset) / (range * range), 0.0f);
        contribution += pointLightColor[lightIndex] * attenuation;
    }
    return contribution;
}
VSOutput VSMain(VSInput input)
{
    VSOutput output;
    output.position = mul(float4(input.position, 1.0f), worldViewProjection);
    float4 legacyLight = float4(input.light) + colorAdjustment;
    legacyLight += EvaluatePointLights(input.position);
    output.diffuse = saturate(legacyLight / 255.0f);
    output.specular = saturate((legacyLight.rgb - 256.0f) / 255.0f);
    float colorClipLevel = colorClipParameters.x > 0.5f
        ? saturate(floor(max(output.position.w - colorClipParameters.y, 0.0f)
            * colorClipParameters.z) / 256.0f)
        : 0.0f;
    output.diffuse *= 1.0f - colorClipLevel;
    output.specular = lerp(output.specular, colorClipTarget.rgb, colorClipLevel);
    output.uv0 = input.uv0 + textureStages[0].xy;
    output.uv1 = input.uv1 + textureStages[1].xy;
    output.uv2 = input.uv2 + textureStages[2].xy;
    output.uv3 = input.uv3 + textureStages[3].xy;
    output.uv4 = input.uv4 + textureStages[4].xy;
    output.uv5 = input.uv5 + textureStages[5].xy;
    output.uv6 = input.uv6 + textureStages[6].xy;
    output.uv7 = input.uv7 + textureStages[7].xy;
    output.fogAmount = fogParameters.x > 0.5f
        ? saturate((output.position.w - fogParameters.y) * fogParameters.z)
        : 0.0f;
    float4 worldPosition = float4(input.position, 1.0f);
    output.lightPosition0 = mul(worldPosition, lightViewProjection[0]);
    output.lightPosition1 = mul(worldPosition, lightViewProjection[1]);
    output.lightPosition2 = mul(worldPosition, lightViewProjection[2]);
    return output;
}

bool InsideShadowCascade(float3 projected, float coverage)
{
    return max(abs(projected.x), abs(projected.y)) < coverage &&
        projected.z >= 0.0f && projected.z <= 1.0f;
}
float ShadowCascadeBlend(float3 projected, float coverage)
{
    float width = max(shadowCascadeCoverage.w, 0.001f);
    return smoothstep(max(coverage - width, 0.0f), coverage,
        max(abs(projected.x), abs(projected.y)));
}
float2 ShadowReceiverGradient(float3 projected)
{
    float3 coordinate = float3(projected.x * 0.5f + 0.5f,
        -projected.y * 0.5f + 0.5f, projected.z);
    float3 dx = ddx(coordinate);
    float3 dy = ddy(coordinate);
    float derivativeScale = max(max(abs(dx.x), abs(dx.y)),
        max(abs(dy.x), abs(dy.y)));
    dx /= max(derivativeScale, 1e-20f);
    dy /= max(derivativeScale, 1e-20f);
    float determinant = dx.x * dy.y - dx.y * dy.x;
    if(abs(determinant) < 0.000001f)
        return float2(0.0f, 0.0f);
    return float2(dy.y * dx.z - dx.y * dy.z,
        dx.x * dy.z - dy.x * dx.z) / determinant;
}
float CompareShadow(Texture2D<float> depthMap, float2 uv, float referenceDepth,
    float2 gradient, float2 offset)
{
    return depthMap.SampleCmpLevelZero(shadowSampler, uv + offset,
        referenceDepth + dot(offset, gradient));
}
float SampleShadowCascade(Texture2D<float> depthMap, float3 projected,
    float2 gradient)
{
    float texel = max(shadowParameters.z, 0.0000001f);
    float2 uv = float2(projected.x * 0.5f + 0.5f, -projected.y * 0.5f + 0.5f);
    float2 grid = uv / texel - 0.5f;
    float2 fraction = grid - floor(grid);
    float2 base = (floor(grid) + 0.5f) * texel;
    float3 weightX = float3(3.0f - 2.0f * fraction.x, 5.0f,
        1.0f + 2.0f * fraction.x);
    float3 weightY = float3(3.0f - 2.0f * fraction.y, 5.0f,
        1.0f + 2.0f * fraction.y);
    float3 offsetX = float3(-2.0f + (2.0f - fraction.x) / weightX.x,
        (2.0f + fraction.x) / 5.0f, 2.0f + fraction.x / weightX.z);
    float3 offsetY = float3(-2.0f + (2.0f - fraction.y) / weightY.x,
        (2.0f + fraction.y) / 5.0f, 2.0f + fraction.y / weightY.z);
    float referenceDepth = projected.z - max(shadowParameters.y, 0.0f);
    referenceDepth -= texel * (abs(gradient.x) + abs(gradient.y));
    float visibility = 0.0f;
    visibility += weightX.x * weightY.x * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + float2(offsetX.x, offsetY.x) * texel - uv);
    visibility += weightX.y * weightY.x * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + float2(offsetX.y, offsetY.x) * texel - uv);
    visibility += weightX.z * weightY.x * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + float2(offsetX.z, offsetY.x) * texel - uv);
    visibility += weightX.x * weightY.y * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + float2(offsetX.x, offsetY.y) * texel - uv);
    visibility += weightX.y * weightY.y * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + float2(offsetX.y, offsetY.y) * texel - uv);
    visibility += weightX.z * weightY.y * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + float2(offsetX.z, offsetY.y) * texel - uv);
    visibility += weightX.x * weightY.z * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + float2(offsetX.x, offsetY.z) * texel - uv);
    visibility += weightX.y * weightY.z * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + float2(offsetX.y, offsetY.z) * texel - uv);
    visibility += weightX.z * weightY.z * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + float2(offsetX.z, offsetY.z) * texel - uv);
    return visibility / 81.0f;
}
float EvaluateDirectionalShadow(VSOutput input)
{
    if(shadowParameters.w < 0.5f || shadowParameters.x <= 0.0f)
        return 1.0f;
    float3 nearPoint = input.lightPosition0.xyz / input.lightPosition0.w;
    float3 middlePoint = input.lightPosition1.xyz / input.lightPosition1.w;
    float3 farPoint = input.lightPosition2.xyz / input.lightPosition2.w;
    // Evaluate derivatives before the per-pixel cascade branches.
    float2 nearGradient = ShadowReceiverGradient(nearPoint);
    float2 middleGradient = ShadowReceiverGradient(middlePoint);
    float2 farGradient = ShadowReceiverGradient(farPoint);
    float nearCoverage = shadowCascadeCoverage.x;
    float middleCoverage = shadowCascadeCoverage.y;
    float farCoverage = shadowCascadeCoverage.z;
    if(InsideShadowCascade(nearPoint, nearCoverage))
    {
        float visibility = SampleShadowCascade(shadowMap0, nearPoint,
            nearGradient);
        float blend = ShadowCascadeBlend(nearPoint, nearCoverage);
        if(blend > 0.0f && InsideShadowCascade(middlePoint, middleCoverage))
            visibility = lerp(visibility,
                SampleShadowCascade(shadowMap1, middlePoint,
                    middleGradient), blend);
        return visibility;
    }
    if(InsideShadowCascade(middlePoint, middleCoverage))
    {
        float visibility = SampleShadowCascade(shadowMap1, middlePoint,
            middleGradient);
        float blend = ShadowCascadeBlend(middlePoint, middleCoverage);
        if(blend > 0.0f && InsideShadowCascade(farPoint, farCoverage))
            visibility = lerp(visibility,
                SampleShadowCascade(shadowMap2, farPoint, farGradient), blend);
        return visibility;
    }
    if(InsideShadowCascade(farPoint, farCoverage))
        return lerp(SampleShadowCascade(shadowMap2, farPoint, farGradient), 1.0f,
            ShadowCascadeBlend(farPoint, farCoverage));
    return 1.0f;
}
float3 ApplyTextureOperation(float encoded, float3 textureColor, float3 currentColor)
{
    int operation = int(encoded + 0.5f);
    float3 result = textureColor * currentColor;
    if(operation == 1) result = textureColor;
    else if(operation == 2) result = currentColor;
    else if(operation == 3) result = textureColor * currentColor * 2.0f;
    else if(operation == 4) result = textureColor * currentColor * 4.0f;
    else if(operation == 5) result = textureColor + currentColor;
    else if(operation == 6) result = textureColor + currentColor - 0.5f;
    else if(operation == 7) result = (textureColor + currentColor - 0.5f) * 2.0f;
    else if(operation == 8) result = textureColor - currentColor;
    return saturate(result);
}
float4 PSMain(VSOutput input) : SV_TARGET
{
    float4 color = input.diffuse;
#define APPLY_STAGE(I, TEX, UV) if(textureStages[I].z > 0.5f) { \
        float4 sampleColor = TEX.Sample(stageSampler, UV); \
        color.rgb = ApplyTextureOperation(textureStages[I].w, sampleColor.rgb, color.rgb); \
        color.a *= sampleColor.a; }
    APPLY_STAGE(0, stageTexture0, input.uv0)
    APPLY_STAGE(1, stageTexture1, input.uv1)
    APPLY_STAGE(2, stageTexture2, input.uv2)
    APPLY_STAGE(3, stageTexture3, input.uv3)
    APPLY_STAGE(4, stageTexture4, input.uv4)
    APPLY_STAGE(5, stageTexture5, input.uv5)
    APPLY_STAGE(6, stageTexture6, input.uv6)
    APPLY_STAGE(7, stageTexture7, input.uv7)
#undef APPLY_STAGE
    color.rgb = saturate(color.rgb + input.specular);
    float shadow = EvaluateDirectionalShadow(input);
    color.rgb *= lerp(1.0f, shadow, saturate(shadowParameters.x));
    clip(color.a - alphaRef);
    color.rgb = lerp(color.rgb, fogColor.rgb, input.fogAmount);
    return color;
}
)HLSL";

// GPU skinning transforms positions while smLib3d supplies vertex colour.
const char *kSkinnedShaderSource = R"HLSL(
cbuffer StageConstants : register(b0)
{
    float4x4 worldViewProjection;
    float4 colorAdjustment;
    float4 fogColor;
    float4 fogParameters;
    float4 colorClipParameters;
    float4 colorClipTarget;
    float alphaRef;
    float3 padding;
    float4 textureStages[8];
    float4 pointLightPositionRange[8];
    float4 pointLightColor[8];
    float4 pointLightParameters;
    float4x4 lightViewProjection[3];
    float4 shadowParameters;
    float4 shadowCascadeCoverage;
};
cbuffer BonePalette : register(b1)
{
    float4x4 bones[128];
};
struct ActorBoneLighting
{
    float4 endpointNormal;
    float4 legacyNormal;
};
cbuffer ActorLighting : register(b2)
{
    ActorBoneLighting boneLighting[128];
};
struct VSInput
{
    float3 position : POSITION;
    float4 normal : NORMAL;
    float boneIndex : BLENDINDICES;
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
    float2 uv2 : TEXCOORD2;
    float2 uv3 : TEXCOORD3;
    float2 uv4 : TEXCOORD4;
    float2 uv5 : TEXCOORD5;
    float2 uv6 : TEXCOORD6;
    float2 uv7 : TEXCOORD7;
};
struct VSOutput
{
    float4 position : SV_POSITION;
    float4 diffuse : COLOR0;
    float3 specular : COLOR1;
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
    float2 uv2 : TEXCOORD2;
    float2 uv3 : TEXCOORD3;
    float2 uv4 : TEXCOORD4;
    float2 uv5 : TEXCOORD5;
    float2 uv6 : TEXCOORD6;
    float2 uv7 : TEXCOORD7;
    float fogAmount : TEXCOORD8;
    float4 lightPosition0 : TEXCOORD9;
    float4 lightPosition1 : TEXCOORD10;
    float4 lightPosition2 : TEXCOORD11;
};
float4 EvaluatePointLights(float3 worldPosition)
{
    float4 contribution = 0.0f;
    int lightCount = (int)(pointLightParameters.x + 0.5f);
    for(int lightIndex = 0; lightIndex < 8; ++lightIndex)
    {
        if(lightIndex >= lightCount)
            break;
        float3 offset = worldPosition - pointLightPositionRange[lightIndex].xyz;
        float range = pointLightPositionRange[lightIndex].w;
        float attenuation = max(1.0f - dot(offset, offset) / (range * range), 0.0f);
        contribution += pointLightColor[lightIndex] * attenuation;
    }
    return contribution;
}
float4 EvaluateObjectLight(float4 legacyNormal, uint boneIndex)
{
    float4 coefficient = legacyNormal.w > 0.5f
        ? boneLighting[boneIndex].endpointNormal
        : boneLighting[boneIndex].legacyNormal;
    // Both the source normal and the matrix/light coefficients have already
    // been converted from 24.8 fixed point. Restore the one remaining fONE
    // factor used by AddObjectVertex; 65536 would apply that conversion twice
    // and saturate normals facing the light.
    float shade = floor(dot(float4(legacyNormal.xyz, 1.0f), coefficient) * 256.0f);
    if(legacyNormal.w > 0.5f)
    {
        shade = floor(abs(shade) / 140.0f);
        return float4(110.0f + shade,
            110.0f + floor(shade * 0.93f),
            110.0f + floor(shade * 0.84f), 255.0f);
    }
    shade = trunc(shade / 364.0f) + 208.0f;
    return float4(shade, shade, shade, 255.0f);
}
VSOutput VSMain(VSInput input)
{
    VSOutput output;
	uint boneIndex = (uint)(input.boneIndex + 0.5f);
	float4 world = mul(float4(input.position, 1.0f), bones[boneIndex]);
    output.position = mul(float4(world.xyz, 1.0f), worldViewProjection);
	float4 legacyLight = EvaluateObjectLight(input.normal, boneIndex) + colorAdjustment;
    legacyLight += EvaluatePointLights(world.xyz);
    output.diffuse = saturate(legacyLight / 255.0f);
    output.specular = saturate((legacyLight.rgb - 256.0f) / 255.0f);
    float colorClipLevel = colorClipParameters.x > 0.5f
        ? saturate(floor(max(output.position.w - colorClipParameters.y, 0.0f)
            * colorClipParameters.z) / 256.0f)
        : 0.0f;
    output.diffuse *= 1.0f - colorClipLevel;
    output.specular = lerp(output.specular, colorClipTarget.rgb, colorClipLevel);
    output.uv0 = input.uv0 + textureStages[0].xy;
    output.uv1 = input.uv1 + textureStages[1].xy;
    output.uv2 = input.uv2 + textureStages[2].xy;
    output.uv3 = input.uv3 + textureStages[3].xy;
    output.uv4 = input.uv4 + textureStages[4].xy;
    output.uv5 = input.uv5 + textureStages[5].xy;
    output.uv6 = input.uv6 + textureStages[6].xy;
    output.uv7 = input.uv7 + textureStages[7].xy;
    output.fogAmount = fogParameters.x > 0.5f
        ? saturate((output.position.w - fogParameters.y) * fogParameters.z)
        : 0.0f;
    output.lightPosition0 = mul(world, lightViewProjection[0]);
    output.lightPosition1 = mul(world, lightViewProjection[1]);
    output.lightPosition2 = mul(world, lightViewProjection[2]);
    return output;
}
)HLSL";

const char *kShadowShaderSource = R"HLSL(
Texture2D alphaTexture : register(t0);
SamplerState alphaSampler : register(s0);
cbuffer StageConstants : register(b0)
{
    float4x4 worldViewProjection;
    float4 colorAdjustment;
    float4 fogColor;
    float4 fogParameters;
    float4 colorClipParameters;
    float4 colorClipTarget;
    float alphaRef;
    float3 padding;
    float4 textureStages[8];
    float4 pointLightPositionRange[8];
    float4 pointLightColor[8];
    float4 pointLightParameters;
    float4x4 lightViewProjection[3];
    float4 shadowParameters;
    float4 shadowCascadeCoverage;
};
cbuffer BonePalette : register(b1)
{
    float4x4 bones[128];
};
struct StaticInput
{
    float3 position : POSITION;
    float2 uv : TEXCOORD0;
};
struct SkinnedInput
{
    float3 position : POSITION;
    float boneIndex : BLENDINDICES;
    float2 uv : TEXCOORD0;
};
struct ShadowOutput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
};
ShadowOutput VSStatic(StaticInput input)
{
    ShadowOutput output;
    output.position = mul(float4(input.position, 1.0f), worldViewProjection);
    output.uv = input.uv + textureStages[0].xy;
    return output;
}
ShadowOutput VSSkinned(SkinnedInput input)
{
    ShadowOutput output;
    uint boneIndex = (uint)(input.boneIndex + 0.5f);
    float4 world = mul(float4(input.position, 1.0f), bones[boneIndex]);
    output.position = mul(float4(world.xyz, 1.0f), worldViewProjection);
    output.uv = input.uv + textureStages[0].xy;
    return output;
}
void PSShadow(ShadowOutput input)
{
    if(alphaRef > 0.0f)
        clip(alphaTexture.Sample(alphaSampler, input.uv).a - alphaRef);
}
)HLSL";

template <typename T> void SafeRelease(T **value)
{
	if (value && *value)
	{
		(*value)->Release();
		*value = 0;
	}
	}

	bool CompileShader(const char *source, const char *entryPoint, const char *target, ID3DBlob **shaderBlob)
	{
		UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_PACK_MATRIX_ROW_MAJOR;
#ifdef NDEBUG
		flags |= D3DCOMPILE_OPTIMIZATION_LEVEL3;
#else
		flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
		ID3DBlob *errorBlob = 0;
		HRESULT hr = D3DCompile(
			source,
			strlen(source),
			"StageShader",
			NULL,
			NULL,
			entryPoint,
			target,
			flags,
			0,
			shaderBlob,
			&errorBlob);

		if(FAILED(hr))
		{
			if(errorBlob)
			{
				Log::getInstance()->output(LOG_ERROR, "D3DCompile %s failed: %s", entryPoint, (const char *)errorBlob->GetBufferPointer());
				errorBlob->Release();
			}
			else
			{
				Log::getInstance()->output(LOG_ERROR, "D3DCompile %s failed: 0x%08X", entryPoint, hr);
			}
			return false;
		}

		SafeRelease(&errorBlob);
		return true;
	}

	bool CreateBlendState(
		ID3D11Device *device,
		BOOL enable,
		D3D11_BLEND source,
		D3D11_BLEND destination,
		ID3D11BlendState **state)
	{
		auto alphaFactor = [](D3D11_BLEND factor) {
			switch(factor)
			{
			case D3D11_BLEND_SRC_COLOR: return D3D11_BLEND_SRC_ALPHA;
			case D3D11_BLEND_INV_SRC_COLOR: return D3D11_BLEND_INV_SRC_ALPHA;
			case D3D11_BLEND_DEST_COLOR: return D3D11_BLEND_DEST_ALPHA;
			case D3D11_BLEND_INV_DEST_COLOR: return D3D11_BLEND_INV_DEST_ALPHA;
			default: return factor;
			}
		};

		D3D11_BLEND_DESC blendDesc = {};
		blendDesc.RenderTarget[0].BlendEnable = enable;
		blendDesc.RenderTarget[0].SrcBlend = source;
		blendDesc.RenderTarget[0].DestBlend = destination;
		blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
		// D3D11 separates RGB and alpha factors. Legacy D3D and glBlendFunc apply
		// the selected color factor component-wise, so map color factors to their
		// alpha equivalents to keep intermediate-target alpha identical.
		blendDesc.RenderTarget[0].SrcBlendAlpha = alphaFactor(source);
		blendDesc.RenderTarget[0].DestBlendAlpha = alphaFactor(destination);
		blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
		blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

		HRESULT hr = device->CreateBlendState(&blendDesc, state);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateBlendState failed: 0x%08X", hr);
			return false;
		}

		return true;
	}

	bool CreateDepthState(ID3D11Device *device, D3D11_DEPTH_WRITE_MASK writeMask, ID3D11DepthStencilState **state)
	{
		D3D11_DEPTH_STENCIL_DESC depthDesc = {};
		depthDesc.DepthEnable = TRUE;
		depthDesc.DepthWriteMask = writeMask;
		depthDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;

		HRESULT hr = device->CreateDepthStencilState(&depthDesc, state);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateDepthStencilState failed: 0x%08X", hr);
			return false;
		}

		return true;
	}

	bool ConfigureTextureStages(const Priston::Render::MeshBatch &batch, DWORD renderTime,
		const Priston::Render::D3D11BatchTextureSet *textures,
		Priston::Render::StageShaderConstants *constants,
		ID3D11ShaderResourceView **views, int opacityStage = -1)
	{
		using namespace Priston::Render;
		if(!textures || !constants || !views)
			return false;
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
			const unsigned int baseCount = BatchBaseTextureStageCount(batch);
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
			views[stage] = enabled[stage] ? textures->stages[stage] : nullptr;
			float *state = constants->textureStages[stage];
			state[0] = state[1] = 0.0f;
			if(enabled[stage])
				BatchTextureOffset(batch, stage, renderTime, &state[0], &state[1]);
			state[2] = enabled[stage] ? 1.0f : 0.0f;
			const TextureOperation operation = opacityStage >= 0
				? TextureOperation::Modulate : batch.descriptor.textureOperation[stage];
			state[3] = enabled[stage]
				? static_cast<float>(static_cast<unsigned int>(operation)) : 0.0f;
		}
		return true;
	}
}

namespace Priston
{
namespace Render
{
	D3D11StageRenderer::D3D11StageRenderer() :
		vertexShader_(0),
		pixelShader_(0),
		inputLayout_(0),
		constantBuffer_(0),
		sampler_(0),
		singleSidedRasterizerState_(0),
		twoSidedRasterizerState_(0),
		depthWriteState_(0),
		depthReadState_(0),
		skinnedVertexShader_(0),
		skinnedInputLayout_(0),
		paletteBuffer_(0),
		actorLightingBuffer_(0),
		shadowSampler_(0),
		shadowVertexShader_(0),
		skinnedShadowVertexShader_(0),
		shadowPixelShader_(0),
		shadowInputLayout_(0),
		skinnedShadowInputLayout_(0),
		shadowRasterizerState_(0),
		shadowBlendState_(0)
	{
		memset(blendStates_, 0, sizeof(blendStates_));
		memset(shadowViews_, 0, sizeof(shadowViews_));
	}

	D3D11StageRenderer::~D3D11StageRenderer()
	{
		Shutdown();
	}

	bool D3D11StageRenderer::Initialize(ID3D11Device *device)
	{
		if(!device)
			return false;

		Shutdown();

		ID3DBlob *vertexBlob = 0;
		ID3DBlob *pixelBlob = 0;
		if(!CompileShader(kStageShaderSource, "VSMain", "vs_4_0", &vertexBlob) ||
			!CompileShader(kStageShaderSource, "PSMain", "ps_4_0", &pixelBlob))
		{
			SafeRelease(&pixelBlob);
			SafeRelease(&vertexBlob);
			return false;
		}

		HRESULT hr = device->CreateVertexShader(vertexBlob->GetBufferPointer(), vertexBlob->GetBufferSize(), NULL, &vertexShader_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateVertexShader failed: 0x%08X", hr);
			SafeRelease(&pixelBlob);
			SafeRelease(&vertexBlob);
			Shutdown();
			return false;
		}

		hr = device->CreatePixelShader(pixelBlob->GetBufferPointer(), pixelBlob->GetBufferSize(), NULL, &pixelShader_);
		SafeRelease(&pixelBlob);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreatePixelShader failed: 0x%08X", hr);
			SafeRelease(&vertexBlob);
			Shutdown();
			return false;
		}

		D3D11_INPUT_ELEMENT_DESC elements[] = {
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, x)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "COLOR", 0, DXGI_FORMAT_R16G16B16A16_SINT, 0, static_cast<UINT>(offsetof(WorldVertex, light)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 0 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 1 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 2, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 2 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 3, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 3 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 4, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 4 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 5, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 5 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 6, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 6 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 7, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 7 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 }
		};

		hr = device->CreateInputLayout(elements, sizeof(elements) / sizeof(elements[0]), vertexBlob->GetBufferPointer(), vertexBlob->GetBufferSize(), &inputLayout_);
		SafeRelease(&vertexBlob);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateInputLayout failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_BUFFER_DESC constantDesc = {};
		// Dynamic + Map(WRITE_DISCARD): the constants change for every batch, so a
		// DEFAULT buffer updated via UpdateSubresource forced a driver rename/stall
		// per batch. A discard-mapped dynamic buffer lets the driver pipeline it.
		constantDesc.Usage = D3D11_USAGE_DYNAMIC;
		constantDesc.ByteWidth = sizeof(StageShaderConstants);
		constantDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		constantDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		hr = device->CreateBuffer(&constantDesc, NULL, &constantBuffer_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateBuffer constants failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_SAMPLER_DESC samplerDesc = {};
		samplerDesc.Filter = D3D11_FILTER_ANISOTROPIC;
		samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
		samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
		samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
		samplerDesc.MaxAnisotropy = 16;
		samplerDesc.MipLODBias = 0.0f; // Match the OpenGL texture footprint without sharpening aliasing.
		samplerDesc.MinLOD = 0.0f;
		samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
		hr = device->CreateSamplerState(&samplerDesc, &sampler_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateSamplerState failed: 0x%08X", hr);
			Shutdown();
			return false;
		}
		D3D11_SAMPLER_DESC shadowSamplerDesc = {};
		shadowSamplerDesc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
		shadowSamplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
		shadowSamplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
		shadowSamplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
		shadowSamplerDesc.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
		shadowSamplerDesc.MinLOD = 0.0f;
		shadowSamplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
		hr = device->CreateSamplerState(&shadowSamplerDesc, &shadowSampler_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR,
				"CreateSamplerState shadow comparison failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_RASTERIZER_DESC rasterizerDesc = {};
		rasterizerDesc.FillMode = D3D11_FILL_SOLID;
		rasterizerDesc.CullMode = D3D11_CULL_BACK;
		// D3D7's D3DCULL_CW removes clockwise triangles, leaving CCW faces.
		rasterizerDesc.FrontCounterClockwise = TRUE;
		rasterizerDesc.DepthClipEnable = TRUE;
		rasterizerDesc.ScissorEnable = TRUE;
		hr = device->CreateRasterizerState(&rasterizerDesc, &singleSidedRasterizerState_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateRasterizerState failed: 0x%08X", hr);
			Shutdown();
			return false;
		}
		rasterizerDesc.CullMode = D3D11_CULL_NONE;
		hr = device->CreateRasterizerState(&rasterizerDesc, &twoSidedRasterizerState_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateRasterizerState (two-sided) failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		if(!CreateBlendState(device, FALSE, D3D11_BLEND_ONE, D3D11_BLEND_ZERO, &blendStates_[static_cast<int>(BlendMode::Opaque)]) ||
			!CreateBlendState(device, TRUE, D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA, &blendStates_[static_cast<int>(BlendMode::Alpha)]) ||
			!CreateBlendState(device, TRUE, D3D11_BLEND_SRC_COLOR, D3D11_BLEND_INV_SRC_COLOR, &blendStates_[static_cast<int>(BlendMode::Color)]) ||
			!CreateBlendState(device, TRUE, D3D11_BLEND_ZERO, D3D11_BLEND_SRC_COLOR, &blendStates_[static_cast<int>(BlendMode::Shadow)]) ||
			!CreateBlendState(device, TRUE, D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_ONE, &blendStates_[static_cast<int>(BlendMode::Additive)]) ||
			!CreateBlendState(device, TRUE, D3D11_BLEND_SRC_COLOR, D3D11_BLEND_ONE, &blendStates_[static_cast<int>(BlendMode::AdditiveColor)]) ||
			!CreateBlendState(device, TRUE, D3D11_BLEND_ZERO, D3D11_BLEND_INV_SRC_COLOR, &blendStates_[static_cast<int>(BlendMode::InverseShadow)]) ||
			!CreateDepthState(device, D3D11_DEPTH_WRITE_MASK_ALL, &depthWriteState_) ||
			!CreateDepthState(device, D3D11_DEPTH_WRITE_MASK_ZERO, &depthReadState_))
		{
			Shutdown();
			return false;
		}

		// GPU skinning pipeline: skinned vertex shader, its input layout, and the
		// per-frame bone palette constant buffer (bound at b1).
		ID3DBlob *skinnedBlob = 0;
		if(!CompileShader(kSkinnedShaderSource, "VSMain", "vs_4_0", &skinnedBlob))
		{
			Shutdown();
			return false;
		}
		hr = device->CreateVertexShader(skinnedBlob->GetBufferPointer(), skinnedBlob->GetBufferSize(), NULL, &skinnedVertexShader_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateVertexShader (skinned) failed: 0x%08X", hr);
			SafeRelease(&skinnedBlob);
			Shutdown();
			return false;
		}

		D3D11_INPUT_ELEMENT_DESC skinnedElements[] = {
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, position)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "NORMAL", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, normal)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "BLENDINDICES", 0, DXGI_FORMAT_R32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, boneIndex)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 0 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 1 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 2, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 2 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 3, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 3 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 4, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 4 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 5, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 5 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 6, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 6 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 7, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 7 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 }
		};
		hr = device->CreateInputLayout(skinnedElements, sizeof(skinnedElements) / sizeof(skinnedElements[0]), skinnedBlob->GetBufferPointer(), skinnedBlob->GetBufferSize(), &skinnedInputLayout_);
		SafeRelease(&skinnedBlob);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateInputLayout (skinned) failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_BUFFER_DESC paletteDesc = {};
		paletteDesc.Usage = D3D11_USAGE_DYNAMIC;
		paletteDesc.ByteWidth = kMaxSkinningBones * 16 * sizeof(float);
		paletteDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		paletteDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		hr = device->CreateBuffer(&paletteDesc, NULL, &paletteBuffer_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateBuffer bone palette failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_BUFFER_DESC lightingDesc = {};
		lightingDesc.Usage = D3D11_USAGE_DYNAMIC;
		lightingDesc.ByteWidth = kMaxSkinningBones * sizeof(ActorBoneLighting);
		lightingDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		lightingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		hr = device->CreateBuffer(&lightingDesc, NULL, &actorLightingBuffer_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR,
				"CreateBuffer actor lighting failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		ID3DBlob *shadowVertexBlob = nullptr;
		ID3DBlob *skinnedShadowVertexBlob = nullptr;
		ID3DBlob *shadowPixelBlob = nullptr;
		if(!CompileShader(kShadowShaderSource, "VSStatic", "vs_4_0", &shadowVertexBlob) ||
			!CompileShader(kShadowShaderSource, "VSSkinned", "vs_4_0", &skinnedShadowVertexBlob) ||
			!CompileShader(kShadowShaderSource, "PSShadow", "ps_4_0", &shadowPixelBlob))
		{
			SafeRelease(&shadowVertexBlob);
			SafeRelease(&skinnedShadowVertexBlob);
			SafeRelease(&shadowPixelBlob);
			Shutdown();
			return false;
		}
		hr = device->CreateVertexShader(shadowVertexBlob->GetBufferPointer(),
			shadowVertexBlob->GetBufferSize(), nullptr, &shadowVertexShader_);
		if(SUCCEEDED(hr))
			hr = device->CreateVertexShader(skinnedShadowVertexBlob->GetBufferPointer(),
				skinnedShadowVertexBlob->GetBufferSize(), nullptr, &skinnedShadowVertexShader_);
		if(SUCCEEDED(hr))
			hr = device->CreatePixelShader(shadowPixelBlob->GetBufferPointer(),
				shadowPixelBlob->GetBufferSize(), nullptr, &shadowPixelShader_);
		SafeRelease(&shadowPixelBlob);
		if(FAILED(hr))
		{
			SafeRelease(&shadowVertexBlob);
			SafeRelease(&skinnedShadowVertexBlob);
			Log::getInstance()->output(LOG_ERROR,
				"CreateShader directional shadow failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		const D3D11_INPUT_ELEMENT_DESC shadowElements[] = {
			{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,
				static_cast<UINT>(offsetof(WorldVertex, x)), D3D11_INPUT_PER_VERTEX_DATA, 0},
			{"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0,
				static_cast<UINT>(offsetof(WorldVertex, uv)), D3D11_INPUT_PER_VERTEX_DATA, 0}};
		hr = device->CreateInputLayout(shadowElements,
			static_cast<UINT>(sizeof(shadowElements) / sizeof(shadowElements[0])),
			shadowVertexBlob->GetBufferPointer(), shadowVertexBlob->GetBufferSize(),
			&shadowInputLayout_);
		SafeRelease(&shadowVertexBlob);
		const D3D11_INPUT_ELEMENT_DESC skinnedShadowElements[] = {
			{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,
				static_cast<UINT>(offsetof(SkinnedVertex, position)), D3D11_INPUT_PER_VERTEX_DATA, 0},
			{"BLENDINDICES", 0, DXGI_FORMAT_R32_FLOAT, 0,
				static_cast<UINT>(offsetof(SkinnedVertex, boneIndex)), D3D11_INPUT_PER_VERTEX_DATA, 0},
			{"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0,
				static_cast<UINT>(offsetof(SkinnedVertex, uv)), D3D11_INPUT_PER_VERTEX_DATA, 0}};
		if(SUCCEEDED(hr))
			hr = device->CreateInputLayout(skinnedShadowElements,
				static_cast<UINT>(sizeof(skinnedShadowElements) / sizeof(skinnedShadowElements[0])),
				skinnedShadowVertexBlob->GetBufferPointer(),
				skinnedShadowVertexBlob->GetBufferSize(), &skinnedShadowInputLayout_);
		SafeRelease(&skinnedShadowVertexBlob);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR,
				"CreateInputLayout directional shadow failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_RASTERIZER_DESC shadowRasterizer = {};
		shadowRasterizer.FillMode = D3D11_FILL_SOLID;
		shadowRasterizer.CullMode = D3D11_CULL_NONE;
		shadowRasterizer.DepthBias = 30;
		shadowRasterizer.SlopeScaledDepthBias = 1.0f;
		shadowRasterizer.DepthBiasClamp = 0.0f;
		shadowRasterizer.DepthClipEnable = TRUE;
		hr = device->CreateRasterizerState(&shadowRasterizer, &shadowRasterizerState_);
		D3D11_BLEND_DESC shadowBlend = {};
		shadowBlend.RenderTarget[0].RenderTargetWriteMask = 0;
		if(SUCCEEDED(hr))
			hr = device->CreateBlendState(&shadowBlend, &shadowBlendState_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR,
				"CreateState directional shadow failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		return true;
	}

	void D3D11StageRenderer::Shutdown()
	{
		SafeRelease(&shadowBlendState_);
		SafeRelease(&shadowRasterizerState_);
		SafeRelease(&skinnedShadowInputLayout_);
		SafeRelease(&shadowInputLayout_);
		SafeRelease(&shadowPixelShader_);
		SafeRelease(&skinnedShadowVertexShader_);
		SafeRelease(&shadowVertexShader_);
		SafeRelease(&shadowSampler_);
		memset(shadowViews_, 0, sizeof(shadowViews_));
		SafeRelease(&actorLightingBuffer_);
		SafeRelease(&paletteBuffer_);
		SafeRelease(&skinnedInputLayout_);
		SafeRelease(&skinnedVertexShader_);
		SafeRelease(&depthReadState_);
		SafeRelease(&depthWriteState_);
		for(int i = 0; i < static_cast<int>(BlendMode::Count); ++i)
			SafeRelease(&blendStates_[i]);
		SafeRelease(&twoSidedRasterizerState_);
		SafeRelease(&singleSidedRasterizerState_);
		SafeRelease(&sampler_);
		SafeRelease(&constantBuffer_);
		SafeRelease(&inputLayout_);
		SafeRelease(&pixelShader_);
		SafeRelease(&vertexShader_);
	}

	static bool UpdateStageConstants(ID3D11DeviceContext *context, ID3D11Buffer *cb,
		const StageShaderConstants &data, DrawStatistics *statistics)
	{
		D3D11_MAPPED_SUBRESOURCE mapped;
		const HRESULT result = context->Map(cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
		if(FAILED(result))
		{
			Log::getInstance()->output(LOG_ERROR,
				"D3D11 stage constant-buffer map failed: 0x%08X", result);
			return false;
		}
		memcpy(mapped.pData, &data, sizeof(StageShaderConstants));
		context->Unmap(cb, 0);
		if(statistics)
		{
			++statistics->constantBufferUpdates;
			statistics->constantBufferBytes += sizeof(StageShaderConstants);
		}
		return true;
	}

	void D3D11StageRenderer::Draw(
		ID3D11DeviceContext *context,
		const D3D11Mesh &mesh,
		const StageShaderConstants &constants,
		const FramePointLights &frameLights,
		DWORD renderTime,
		bool depthWriteEnabled,
		const std::vector<D3D11BatchTextureSet> *batchTextures)
	{
		if(!context || mesh.Empty() || !vertexShader_ || !pixelShader_ || !inputLayout_ || !constantBuffer_)
			return;

		UINT stride = mesh.VertexStride();
		UINT offset = 0;
		ID3D11Buffer *vertexBuffer = mesh.VertexBuffer();
		ID3D11Buffer *indexBuffer = mesh.IndexBuffer();
		context->IASetInputLayout(inputLayout_);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &offset);
		context->IASetIndexBuffer(indexBuffer, DXGI_FORMAT_R32_UINT, 0);

		context->VSSetShader(vertexShader_, NULL, 0);
		context->PSSetShader(pixelShader_, NULL, 0);
		context->VSSetConstantBuffers(0, 1, &constantBuffer_);
		context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		context->PSSetSamplers(0, 1, &sampler_);
		context->PSSetSamplers(1, 1, &shadowSampler_);
		context->PSSetShaderResources(8, kDirectionalShadowCascadeCount, shadowViews_);
		context->RSSetState(singleSidedRasterizerState_);
		float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

		const std::vector<MeshBatch> &batches = mesh.Batches();
		if(batches.empty())
		{
			StageShaderConstants drawConstants = constants;
			statistics_.pointLightsSelected += SelectBatchPointLights(
				frameLights, nullptr, nullptr, &drawConstants);
			drawConstants.alphaRef = 0.0f;
			memset(drawConstants.textureStages, 0, sizeof(drawConstants.textureStages));
			ID3D11ShaderResourceView *nullViews[kMaxMaterialTextureStages] = {};
			context->OMSetDepthStencilState(depthWriteEnabled ? depthWriteState_ : depthReadState_, 0);
			context->OMSetBlendState(blendStates_[static_cast<int>(BlendMode::Opaque)], blendFactor, 0xFFFFFFFF);
			context->PSSetShaderResources(0, kMaxMaterialTextureStages, nullViews);
			if(!UpdateStageConstants(context, constantBuffer_, drawConstants, &statistics_))
				return;
			++statistics_.submittedDraws;
			statistics_.submittedTriangles += mesh.IndexCount() / 3;
			context->DrawIndexed(mesh.IndexCount(), 0, 0);
			return;
		}

		// Track the last bound pipeline state so consecutive batches that share it
		// skip the redundant API calls (a major D3D11 CPU cost). The sentinels force
		// the first batch to bind.
		ID3D11DepthStencilState *lastDepth = 0;
		ID3D11BlendState *lastBlend = 0;
		ID3D11ShaderResourceView *lastViews[kMaxMaterialTextureStages];
		for(auto &view : lastViews) view = reinterpret_cast<ID3D11ShaderResourceView *>(~uintptr_t(0));
		ID3D11RasterizerState *lastRasterizer = 0;
		bool stateBound = false;

		// Match smRENDER3D's material-list order exactly: normal front, normal
		// rear (reverse registration), render_latter front, render_latter rear.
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

				const D3D11BatchTextureSet *textures = batchTextures && i < batchTextures->size()
					? &(*batchTextures)[i] : nullptr;
				const smTEXTUREHANDLE *texture = ResolveBatchTexture(batch, renderTime, 0);

				// Mirror of the OpenGL backend: a material with no texture at all
				// (NULL handle, TextureCounter == 0) is meant to be invisible. Drawing
				// it would produce an opaque (white) surface from the raw vertex colour.
				// Skip it so it renders transparent. Keyed on the handle being NULL, not
				// on a missing SRV (a load-failure of an existing texture still draws).
				if(!texture || !textures || !textures->stages[0])
					continue;

				bool alphaTest = BatchUsesAlphaTest(batch, texture);
				if (!VisibleBatch(batch, constants))
				{
					continue;
				}

				const int blendIndex = static_cast<int>(BatchBlendMode(batch));

				StageShaderConstants drawConstants = constants;
				statistics_.pointLightsTested += std::min(frameLights.count, kMaxFramePointLights);
				statistics_.pointLightsSelected += SelectBatchPointLights(
					frameLights, &batch, nullptr, &drawConstants);
				drawConstants.alphaRef = alphaTest ? constants.alphaRef : 0.0f;
				ID3D11ShaderResourceView *views[kMaxMaterialTextureStages] = {};
				if(!ConfigureTextureStages(batch, renderTime, textures, &drawConstants, views))
					continue;

				ID3D11DepthStencilState *depthState = depthWriteEnabled && BatchWritesDepth(batch)
					? depthWriteState_ : depthReadState_;
				ID3D11BlendState *blendState = blendStates_[blendIndex];
				ID3D11RasterizerState *rasterizerState = batch.descriptor.cullMode == CullMode::None ? twoSidedRasterizerState_ : singleSidedRasterizerState_;
				if(!stateBound || depthState != lastDepth)
				{
					context->OMSetDepthStencilState(depthState, 0);
					lastDepth = depthState;
					++statistics_.pipelineStateChanges;
				}
				if(!stateBound || blendState != lastBlend)
				{
					context->OMSetBlendState(blendState, blendFactor, 0xFFFFFFFF);
					lastBlend = blendState;
					++statistics_.pipelineStateChanges;
				}
				if(!stateBound || memcmp(views, lastViews, sizeof(views)) != 0)
				{
					context->PSSetShaderResources(0, kMaxMaterialTextureStages, views);
					memcpy(lastViews, views, sizeof(views));
					++statistics_.textureBindings;
				}
				if(!stateBound || rasterizerState != lastRasterizer)
				{
					context->RSSetState(rasterizerState);
					lastRasterizer = rasterizerState;
					++statistics_.pipelineStateChanges;
				}
				stateBound = true;

				if(!UpdateStageConstants(context, constantBuffer_, drawConstants, &statistics_))
					return;
				++statistics_.submittedDraws;
				statistics_.submittedTriangles += batch.indexCount / 3;
				context->DrawIndexed(batch.indexCount, batch.firstIndex, 0);

				const int opacityStage = BatchSecondaryOpacityStage(batch);
				if(opacityStage >= 0 && ConfigureTextureStages(batch, renderTime, textures,
					&drawConstants, views, opacityStage))
				{
					context->OMSetBlendState(blendStates_[static_cast<int>(BlendMode::Alpha)], blendFactor, 0xFFFFFFFF);
					lastBlend = blendStates_[static_cast<int>(BlendMode::Alpha)];
					++statistics_.pipelineStateChanges;
					context->PSSetShaderResources(0, kMaxMaterialTextureStages, views);
					memcpy(lastViews, views, sizeof(views));
					++statistics_.textureBindings;
					if(!UpdateStageConstants(context, constantBuffer_, drawConstants, &statistics_))
						return;
					++statistics_.submittedDraws;
					statistics_.submittedTriangles += batch.indexCount / 3;
					context->DrawIndexed(batch.indexCount, batch.firstIndex, 0);
				}
			}
		}
	}

	void D3D11StageRenderer::DrawSkinned(
		ID3D11DeviceContext *context,
		ID3D11Buffer *vertexBuffer,
		ID3D11Buffer *indexBuffer,
		const std::vector<MeshBatch> &batches,
		const float *palette,
		const ActorBoneLighting *boneLighting,
		int boneCount,
		const StageShaderConstants &constants,
		const FramePointLights &frameLights,
		const float worldAnchor[3],
		DWORD renderTime,
		bool depthWriteEnabled,
		const std::vector<D3D11BatchTextureSet> *batchTextures)
	{
		if(!context || !vertexBuffer || !indexBuffer || !palette || !boneLighting ||
			!skinnedVertexShader_ || !pixelShader_ || !skinnedInputLayout_ || !constantBuffer_ ||
			!paletteBuffer_ || !actorLightingBuffer_ || batches.empty() || boneCount <= 0)
			return;

		// Upload the bone palette (clamped to the shader array size) once for the draw.
		if(boneCount > static_cast<int>(kMaxSkinningBones))
			boneCount = static_cast<int>(kMaxSkinningBones);
		D3D11_MAPPED_SUBRESOURCE mappedPalette;
		const HRESULT paletteMap = context->Map(paletteBuffer_, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedPalette);
		if(FAILED(paletteMap))
		{
			Log::getInstance()->output(LOG_ERROR,
				"D3D11 bone-palette map failed: 0x%08X", paletteMap);
			return;
		}
		memcpy(mappedPalette.pData, palette, (size_t)boneCount * 16 * sizeof(float));
		context->Unmap(paletteBuffer_, 0);
		++statistics_.actorPaletteUpdates;
		statistics_.actorPaletteBytes += static_cast<std::uint64_t>(boneCount) * 16 * sizeof(float);

		D3D11_MAPPED_SUBRESOURCE mappedLighting;
		const HRESULT lightingMap = context->Map(actorLightingBuffer_, 0,
			D3D11_MAP_WRITE_DISCARD, 0, &mappedLighting);
		if(FAILED(lightingMap))
		{
			Log::getInstance()->output(LOG_ERROR,
				"D3D11 actor-lighting map failed: 0x%08X", lightingMap);
			return;
		}
		memcpy(mappedLighting.pData, boneLighting,
			(size_t)boneCount * sizeof(ActorBoneLighting));
		context->Unmap(actorLightingBuffer_, 0);
		++statistics_.actorPaletteUpdates;
		statistics_.actorPaletteBytes += static_cast<std::uint64_t>(boneCount) * sizeof(ActorBoneLighting);

		UINT stride = sizeof(SkinnedVertex);
		UINT offset = 0;
		context->IASetInputLayout(skinnedInputLayout_);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &offset);
		context->IASetIndexBuffer(indexBuffer, DXGI_FORMAT_R32_UINT, 0);

		context->VSSetShader(skinnedVertexShader_, NULL, 0);
		context->PSSetShader(pixelShader_, NULL, 0);
		context->VSSetConstantBuffers(0, 1, &constantBuffer_);
		context->VSSetConstantBuffers(1, 1, &paletteBuffer_);
		context->VSSetConstantBuffers(2, 1, &actorLightingBuffer_);
		context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		context->PSSetSamplers(0, 1, &sampler_);
		context->PSSetSamplers(1, 1, &shadowSampler_);
		context->PSSetShaderResources(8, kDirectionalShadowCascadeCount, shadowViews_);
		context->RSSetState(singleSidedRasterizerState_);
		float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

		ID3D11DepthStencilState *lastDepth = 0;
		ID3D11BlendState *lastBlend = 0;
		ID3D11ShaderResourceView *lastViews[kMaxMaterialTextureStages];
		for(auto &view : lastViews) view = reinterpret_cast<ID3D11ShaderResourceView *>(~uintptr_t(0));
		ID3D11RasterizerState *lastRasterizer = 0;
		bool stateBound = false;
		StageShaderConstants actorConstants = constants;
		statistics_.pointLightsTested += std::min(frameLights.count, kMaxFramePointLights);
		statistics_.pointLightsSelected += SelectBatchPointLights(
			frameLights, nullptr, worldAnchor, &actorConstants);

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

				const D3D11BatchTextureSet *textures = batchTextures && i < batchTextures->size()
					? &(*batchTextures)[i] : nullptr;
				const smTEXTUREHANDLE *texture = ResolveBatchTexture(batch, renderTime, 0);

				// Mirror of the OpenGL backend: a material with no texture at all
				// (NULL handle, TextureCounter == 0) is meant to be invisible. Drawing
				// it would produce an opaque (white) surface from the raw vertex colour.
				// Skip it so it renders transparent. Keyed on the handle being NULL, not
				// on a missing SRV (a load-failure of an existing texture still draws).
				if(!texture || !textures || !textures->stages[0])
					continue;

				bool alphaTest = BatchUsesAlphaTest(batch, texture);
				if (!VisibleBatch(batch, constants))
				{
					continue;
				}

				const int blendIndex = static_cast<int>(BatchBlendMode(batch));

				StageShaderConstants drawConstants = actorConstants;
				drawConstants.alphaRef = alphaTest ? constants.alphaRef : 0.0f;
				ID3D11ShaderResourceView *views[kMaxMaterialTextureStages] = {};
				if(!ConfigureTextureStages(batch, renderTime, textures, &drawConstants, views))
					continue;

				ID3D11DepthStencilState *depthState = depthWriteEnabled && BatchWritesDepth(batch)
					? depthWriteState_ : depthReadState_;
				ID3D11BlendState *blendState = blendStates_[blendIndex];
				ID3D11RasterizerState *rasterizerState = batch.descriptor.cullMode == CullMode::None ? twoSidedRasterizerState_ : singleSidedRasterizerState_;
				if(!stateBound || depthState != lastDepth)
				{
					context->OMSetDepthStencilState(depthState, 0);
					lastDepth = depthState;
					++statistics_.pipelineStateChanges;
				}
				if(!stateBound || blendState != lastBlend)
				{
					context->OMSetBlendState(blendState, blendFactor, 0xFFFFFFFF);
					lastBlend = blendState;
					++statistics_.pipelineStateChanges;
				}
				if(!stateBound || memcmp(views, lastViews, sizeof(views)) != 0)
				{
					context->PSSetShaderResources(0, kMaxMaterialTextureStages, views);
					memcpy(lastViews, views, sizeof(views));
					++statistics_.textureBindings;
				}
				if(!stateBound || rasterizerState != lastRasterizer)
				{
					context->RSSetState(rasterizerState);
					lastRasterizer = rasterizerState;
					++statistics_.pipelineStateChanges;
				}
				stateBound = true;

				if(!UpdateStageConstants(context, constantBuffer_, drawConstants, &statistics_))
					return;
				++statistics_.submittedDraws;
				statistics_.submittedTriangles += batch.indexCount / 3;
				context->DrawIndexed(batch.indexCount, batch.firstIndex, 0);

				const int opacityStage = BatchSecondaryOpacityStage(batch);
				if(opacityStage >= 0 && ConfigureTextureStages(batch, renderTime, textures,
					&drawConstants, views, opacityStage))
				{
					context->OMSetBlendState(blendStates_[static_cast<int>(BlendMode::Alpha)], blendFactor, 0xFFFFFFFF);
					lastBlend = blendStates_[static_cast<int>(BlendMode::Alpha)];
					++statistics_.pipelineStateChanges;
					context->PSSetShaderResources(0, kMaxMaterialTextureStages, views);
					memcpy(lastViews, views, sizeof(views));
					++statistics_.textureBindings;
					if(!UpdateStageConstants(context, constantBuffer_, drawConstants, &statistics_))
						return;
					++statistics_.submittedDraws;
					statistics_.submittedTriangles += batch.indexCount / 3;
					context->DrawIndexed(batch.indexCount, batch.firstIndex, 0);
				}
			}
		}
	}

	void D3D11StageRenderer::SetShadowTextures(ID3D11ShaderResourceView *const *views)
	{
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			shadowViews_[cascade] = views ? views[cascade] : nullptr;
	}

	void D3D11StageRenderer::DrawShadow(ID3D11DeviceContext *context,
		const D3D11Mesh &mesh, const StageShaderConstants &constants,
		DWORD renderTime, const std::vector<D3D11BatchTextureSet> *batchTextures)
	{
		if(!context || mesh.Empty() || !shadowVertexShader_ || !shadowPixelShader_ ||
			!shadowInputLayout_ || !constantBuffer_)
			return;

		UINT stride = mesh.VertexStride();
		UINT offset = 0;
		ID3D11Buffer *vertexBuffer = mesh.VertexBuffer();
		ID3D11Buffer *indexBuffer = mesh.IndexBuffer();
		context->IASetInputLayout(shadowInputLayout_);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &offset);
		context->IASetIndexBuffer(indexBuffer, DXGI_FORMAT_R32_UINT, 0);
		context->VSSetShader(shadowVertexShader_, nullptr, 0);
		context->PSSetShader(shadowPixelShader_, nullptr, 0);
		context->VSSetConstantBuffers(0, 1, &constantBuffer_);
		context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		context->PSSetSamplers(0, 1, &sampler_);
		context->RSSetState(shadowRasterizerState_);
		context->OMSetDepthStencilState(depthWriteState_, 0);
		const float blendFactor[4] = {};
		context->OMSetBlendState(shadowBlendState_, blendFactor, 0xffffffffu);

		const std::vector<MeshBatch> &batches = mesh.Batches();
		if(batches.empty())
		{
			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = 0.0f;
			if(UpdateStageConstants(context, constantBuffer_, drawConstants, &statistics_))
			{
				ID3D11ShaderResourceView *empty = nullptr;
				context->PSSetShaderResources(0, 1, &empty);
				context->DrawIndexed(mesh.IndexCount(), 0, 0);
				++statistics_.shadowDraws;
				statistics_.shadowTriangles += mesh.IndexCount() / 3;
			}
			return;
		}

		ID3D11ShaderResourceView *lastAlphaView =
			reinterpret_cast<ID3D11ShaderResourceView *>(~uintptr_t(0));
		unsigned int opaqueFirst = 0;
		unsigned int opaqueCount = 0;
		auto flushOpaque = [&]() -> bool
		{
			if(!opaqueCount)
				return true;
			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = 0.0f;
			if(!UpdateStageConstants(context, constantBuffer_, drawConstants, &statistics_))
				return false;
			context->DrawIndexed(opaqueCount, opaqueFirst, 0);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += opaqueCount / 3;
			opaqueCount = 0;
			return true;
		};
		for(std::size_t index = 0; index < batches.size(); ++index)
		{
			const MeshBatch &batch = batches[index];
			if(!batch.indexCount || !BatchWritesDepth(batch) ||
				!BatchIntersectsClip(batch, constants.worldViewProjection, true))
				continue;

			const smTEXTUREHANDLE *baseTexture = ResolveBatchTexture(batch, renderTime, 0);
			const D3D11BatchTextureSet *textures = batchTextures && index < batchTextures->size()
				? &(*batchTextures)[index] : nullptr;
			if(!baseTexture || !textures || !textures->stages[0])
				continue;
			const bool alphaTest = BatchUsesAlphaTest(batch, baseTexture);
			if(!alphaTest)
			{
				if(opaqueCount && opaqueFirst + opaqueCount != batch.firstIndex &&
					!flushOpaque())
					return;
				if(!opaqueCount)
					opaqueFirst = batch.firstIndex;
				opaqueCount += batch.indexCount;
				continue;
			}
			if(!flushOpaque())
				return;
			const int opacityStage = BatchSecondaryOpacityStage(batch);
			const unsigned int alphaStage = opacityStage >= 0
				? static_cast<unsigned int>(opacityStage) : 0u;
			ID3D11ShaderResourceView *alphaView = alphaTest && textures
				? textures->stages[alphaStage] : nullptr;
			if(alphaTest && !alphaView)
				continue;

			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = alphaTest
				? std::max(constants.alphaRef, kShadowAlphaReference) : 0.0f;
			BatchTextureOffset(batch, alphaStage, renderTime,
				&drawConstants.textureStages[0][0], &drawConstants.textureStages[0][1]);
			if(!UpdateStageConstants(context, constantBuffer_, drawConstants, &statistics_))
				return;
			if(alphaView != lastAlphaView)
			{
				context->PSSetShaderResources(0, 1, &alphaView);
				lastAlphaView = alphaView;
			}
			context->DrawIndexed(batch.indexCount, batch.firstIndex, 0);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += batch.indexCount / 3;
		}
		if(!flushOpaque())
			return;
		ID3D11ShaderResourceView *empty = nullptr;
		context->PSSetShaderResources(0, 1, &empty);
	}

	void D3D11StageRenderer::DrawSkinnedShadow(ID3D11DeviceContext *context,
		ID3D11Buffer *vertexBuffer, ID3D11Buffer *indexBuffer,
		const std::vector<MeshBatch> &batches, const float *palette,
		int boneCount, const StageShaderConstants &constants, DWORD renderTime,
		const std::vector<D3D11BatchTextureSet> *batchTextures)
	{
		if(!context || !vertexBuffer || !indexBuffer || !palette || boneCount <= 0 ||
			batches.empty() || !skinnedShadowVertexShader_ || !shadowPixelShader_ ||
			!skinnedShadowInputLayout_ || !constantBuffer_ || !paletteBuffer_)
			return;
		boneCount = std::min(boneCount, static_cast<int>(kMaxSkinningBones));
		D3D11_MAPPED_SUBRESOURCE mapped = {};
		const HRESULT paletteResult = context->Map(
			paletteBuffer_, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
		if(FAILED(paletteResult))
		{
			Log::getInstance()->output(LOG_ERROR,
				"D3D11 shadow bone-palette map failed: 0x%08X", paletteResult);
			return;
		}
		memcpy(mapped.pData, palette, static_cast<std::size_t>(boneCount) * 16 * sizeof(float));
		context->Unmap(paletteBuffer_, 0);
		++statistics_.actorPaletteUpdates;
		statistics_.actorPaletteBytes +=
			static_cast<std::uint64_t>(boneCount) * 16 * sizeof(float);

		UINT stride = sizeof(SkinnedVertex);
		UINT offset = 0;
		context->IASetInputLayout(skinnedShadowInputLayout_);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &offset);
		context->IASetIndexBuffer(indexBuffer, DXGI_FORMAT_R32_UINT, 0);
		context->VSSetShader(skinnedShadowVertexShader_, nullptr, 0);
		context->PSSetShader(shadowPixelShader_, nullptr, 0);
		context->VSSetConstantBuffers(0, 1, &constantBuffer_);
		context->VSSetConstantBuffers(1, 1, &paletteBuffer_);
		context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		context->PSSetSamplers(0, 1, &sampler_);
		context->RSSetState(shadowRasterizerState_);
		context->OMSetDepthStencilState(depthWriteState_, 0);
		const float blendFactor[4] = {};
		context->OMSetBlendState(shadowBlendState_, blendFactor, 0xffffffffu);

		ID3D11ShaderResourceView *lastAlphaView =
			reinterpret_cast<ID3D11ShaderResourceView *>(~uintptr_t(0));
		unsigned int opaqueFirst = 0;
		unsigned int opaqueCount = 0;
		auto flushOpaque = [&]() -> bool
		{
			if(!opaqueCount)
				return true;
			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = 0.0f;
			if(!UpdateStageConstants(context, constantBuffer_, drawConstants, &statistics_))
				return false;
			context->DrawIndexed(opaqueCount, opaqueFirst, 0);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += opaqueCount / 3;
			opaqueCount = 0;
			return true;
		};
		for(std::size_t index = 0; index < batches.size(); ++index)
		{
			const MeshBatch &batch = batches[index];
			if(!batch.indexCount || !BatchWritesDepth(batch))
				continue;
			const smTEXTUREHANDLE *baseTexture = ResolveBatchTexture(batch, renderTime, 0);
			const D3D11BatchTextureSet *textures = batchTextures && index < batchTextures->size()
				? &(*batchTextures)[index] : nullptr;
			if(!baseTexture || !textures || !textures->stages[0])
				continue;
			const bool alphaTest = BatchUsesAlphaTest(batch, baseTexture);
			if(!alphaTest)
			{
				if(opaqueCount && opaqueFirst + opaqueCount != batch.firstIndex &&
					!flushOpaque())
					return;
				if(!opaqueCount)
					opaqueFirst = batch.firstIndex;
				opaqueCount += batch.indexCount;
				continue;
			}
			if(!flushOpaque())
				return;
			const int opacityStage = BatchSecondaryOpacityStage(batch);
			const unsigned int alphaStage = opacityStage >= 0
				? static_cast<unsigned int>(opacityStage) : 0u;
			ID3D11ShaderResourceView *alphaView = alphaTest && textures
				? textures->stages[alphaStage] : nullptr;
			if(alphaTest && !alphaView)
				continue;

			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = alphaTest
				? std::max(constants.alphaRef, kShadowAlphaReference) : 0.0f;
			BatchTextureOffset(batch, alphaStage, renderTime,
				&drawConstants.textureStages[0][0], &drawConstants.textureStages[0][1]);
			if(!UpdateStageConstants(context, constantBuffer_, drawConstants, &statistics_))
				return;
			if(alphaView != lastAlphaView)
			{
				context->PSSetShaderResources(0, 1, &alphaView);
				lastAlphaView = alphaView;
			}
			context->DrawIndexed(batch.indexCount, batch.firstIndex, 0);
			++statistics_.shadowDraws;
			statistics_.shadowTriangles += batch.indexCount / 3;
		}
		if(!flushOpaque())
			return;
		ID3D11ShaderResourceView *empty = nullptr;
		context->PSSetShaderResources(0, 1, &empty);
	}

}
}
