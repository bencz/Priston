
cbuffer StageConstants : register(b0)
{
    float4x4 worldViewProjection;
    float4 colorAdjustment;
    float4 fogColor;
    float4 fogParameters;
    float4 colorClipParameters;
    float4 colorClipTarget;
    float alphaRef;
    float3 shadowReceiverOrigin;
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
    float4 legacyLight : TEXCOORD13;
    float colorClipLevel : TEXCOORD14;
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
    float2 uv2 : TEXCOORD2;
    float2 uv3 : TEXCOORD3;
    float2 uv4 : TEXCOORD4;
    float2 uv5 : TEXCOORD5;
    float2 uv6 : TEXCOORD6;
    float2 uv7 : TEXCOORD7;
    float fogAmount : TEXCOORD8;
    float3 shadowReceiverPosition : TEXCOORD12;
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
        float inverseRangeSquared = pointLightPositionRange[lightIndex].w;
        float attenuation = max(1.0f - dot(offset, offset) * inverseRangeSquared, 0.0f);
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
    output.legacyLight = legacyLight;
    if(pointLightParameters.y <= 0.5f)
        legacyLight += EvaluatePointLights(world.xyz);
    output.diffuse = saturate(legacyLight / 255.0f);
    output.specular = saturate((legacyLight.rgb - 256.0f) / 255.0f);
    float colorClipLevel = colorClipParameters.x > 0.5f
        ? clamp(floor(max(output.position.w - colorClipParameters.y, 0.0f)
            * colorClipParameters.z), 0.0f, 255.0f) / 256.0f
        : 0.0f;
    output.colorClipLevel = colorClipLevel;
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
    output.shadowReceiverPosition = world.xyz - shadowReceiverOrigin;
    output.lightPosition0 = mul(world, lightViewProjection[0]);
    output.lightPosition1 = mul(world, lightViewProjection[1]);
    output.lightPosition2 = mul(world, lightViewProjection[2]);
    return output;
}
