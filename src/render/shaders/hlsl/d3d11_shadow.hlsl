
Texture2D alphaTexture : register(t0);
SamplerState alphaSampler : register(s0);
Texture2D opacityTexture : register(t6);
SamplerState assetSamplers[8] : register(s2);
struct StaticInput
{
    float3 position : POSITION;
    float2 uv : TEXCOORD0;
    float2 opacityUv : TEXCOORD6;
    int4 light : COLOR0;
};
struct SkinnedInput
{
    float3 position : POSITION;
    float4 joints : BLENDINDICES;
    float4 weights : BLENDWEIGHT;
    float2 uv : TEXCOORD0;
    float2 opacityUv : TEXCOORD6;
    int4 light : COLOR0;
    float lightingMode : COLOR1;
};
struct ShadowOutput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float2 opacityUv : TEXCOORD1;
    float alpha : TEXCOORD2;
};
ShadowOutput VSStatic(StaticInput input)
{
    ShadowOutput output;
    output.position = mul(float4(input.position, 1.0f), worldViewProjection);
    output.uv = input.uv + textureStages[0].xy;
    output.opacityUv = input.opacityUv;
    output.alpha = saturate(input.light.a / 255.0f);
    return output;
}
ShadowOutput VSSkinned(SkinnedInput input)
{
    ShadowOutput output;
    float3 world = SkinPosition(SkinTransform(input.joints, input.weights), input.position);
    output.position = mul(float4(world, 1.0f), worldViewProjection);
    output.uv = input.uv + textureStages[0].xy;
    output.opacityUv = input.opacityUv;
    output.alpha = input.lightingMode > 0.5f ? 1.0f : saturate(input.light.a / 255.0f);
    return output;
}
void PSShadow(ShadowOutput input)
{
    if(alphaRef > 0.0f)
    {
        if(materialParameters.x > 0.5f)
        {
            float alpha = materialBaseColor.a * input.alpha;
            if(textureStages[0].z > 0.5f) alpha *= alphaTexture.Sample(assetSamplers[0], input.uv).a;
            if(textureStages[6].z > 0.5f) alpha *= opacityTexture.Sample(assetSamplers[6], input.opacityUv)[(int)materialChannels.w];
            clip(alpha - alphaRef);
        }
        else clip(alphaTexture.Sample(alphaSampler, input.uv).a - alphaRef);
    }
}
