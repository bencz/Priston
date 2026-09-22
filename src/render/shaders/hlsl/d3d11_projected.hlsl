
cbuffer ProjectedConstants : register(b0)
{
    float4x4 ortho;
    float4 outlineColor;
    float4 materialLayers[8];
    float alphaRef;
    float outline;
    float2 padding;
};
Texture2D stageTexture0 : register(t0);
Texture2D stageTexture1 : register(t1);
Texture2D stageTexture2 : register(t2);
Texture2D stageTexture3 : register(t3);
Texture2D stageTexture4 : register(t4);
Texture2D stageTexture5 : register(t5);
Texture2D stageTexture6 : register(t6);
Texture2D stageTexture7 : register(t7);
SamplerState stageSampler0 : register(s0);
SamplerState stageSampler1 : register(s1);
SamplerState stageSampler2 : register(s2);
SamplerState stageSampler3 : register(s3);
SamplerState stageSampler4 : register(s4);
SamplerState stageSampler5 : register(s5);
SamplerState stageSampler6 : register(s6);
SamplerState stageSampler7 : register(s7);

struct VSInput
{
    float3 position : POSITION;
    float rhw : TEXCOORD8;
    float4 diffuse : COLOR0;
    float4 specular : COLOR1;
    float4 fogColor : COLOR2;
    float fogAmount : TEXCOORD9;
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
    float4 fogColor : COLOR2;
    float fogAmount : TEXCOORD8;
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
    float2 uv2 : TEXCOORD2;
    float2 uv3 : TEXCOORD3;
    float2 uv4 : TEXCOORD4;
    float2 uv5 : TEXCOORD5;
    float2 uv6 : TEXCOORD6;
    float2 uv7 : TEXCOORD7;
};
VSOutput VSMain(VSInput input)
{
    VSOutput output;
    float4 projected = mul(float4(input.position, 1.0f), ortho);
    float clipW = input.rhw > 0.0000001f ? rcp(input.rhw) : 1.0f;
    output.position = float4(projected.xyz * clipW, clipW);
    output.diffuse = input.diffuse;
    output.specular = input.specular.rgb;
    output.fogColor = input.fogColor;
    output.fogAmount = input.fogAmount;
    output.uv0 = input.uv0; output.uv1 = input.uv1;
    output.uv2 = input.uv2; output.uv3 = input.uv3;
    output.uv4 = input.uv4; output.uv5 = input.uv5;
    output.uv6 = input.uv6; output.uv7 = input.uv7;
    return output;
}

float4 PSMain(VSOutput input) : SV_TARGET
{
    float4 color = input.diffuse;
#define APPLY_STAGE(I, TEX, SAMP, UV) if(materialLayers[I].z > 0.5f) { \
        float4 textureColor = materialLayers[I].y > 0.5f ? TEX.Sample(SAMP, UV) : float4(1,1,1,1); \
        if(outline < 0.5f) color.rgb = ApplyTextureOperation(materialLayers[I].x, textureColor.rgb, color.rgb); \
        color.a *= textureColor.a; }
    APPLY_STAGE(0, stageTexture0, stageSampler0, input.uv0)
    APPLY_STAGE(1, stageTexture1, stageSampler1, input.uv1)
    APPLY_STAGE(2, stageTexture2, stageSampler2, input.uv2)
    APPLY_STAGE(3, stageTexture3, stageSampler3, input.uv3)
    APPLY_STAGE(4, stageTexture4, stageSampler4, input.uv4)
    APPLY_STAGE(5, stageTexture5, stageSampler5, input.uv5)
    APPLY_STAGE(6, stageTexture6, stageSampler6, input.uv6)
    APPLY_STAGE(7, stageTexture7, stageSampler7, input.uv7)
#undef APPLY_STAGE
    if(outline > 0.5f) color.rgb *= outlineColor.rgb;
    color.rgb = saturate(color.rgb + input.specular);
    clip(color.a - alphaRef);
    color.rgb = lerp(color.rgb, input.fogColor.rgb, saturate(input.fogAmount));
    return color;
}
