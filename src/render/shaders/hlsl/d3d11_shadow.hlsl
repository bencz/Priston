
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
