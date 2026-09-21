struct VSOutput
{
    float4 position : SV_POSITION;
    // Environment mode carries raw vertex-local RGBA here; that path rebuilds
    // diffuse in PS. Reuse keeps the GL-equivalent interface below 64 scalars.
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
    float3 shadingNormal : TEXCOORD15;
    float4 lightPosition0 : TEXCOORD9;
    float4 lightPosition1 : TEXCOORD10;
    float4 lightPosition2 : TEXCOORD11;
};
