
Texture2D primaryTexture : register(t0);
Texture2D secondaryTexture : register(t1);
SamplerState sceneSampler : register(s0);
cbuffer FilterConstants : register(b0)
{
    float4 controls;
    int passMode;
    float3 padding;
};
struct VSOut { float4 position : SV_POSITION; float2 uv : TEXCOORD0; };
VSOut VSMain(uint vertexId : SV_VertexID)
{
    float2 positions[3] = { float2(-1.0, -1.0), float2(-1.0, 3.0), float2(3.0, -1.0) };
    VSOut output;
    float2 position = positions[vertexId];
    output.position = float4(position, 0.0, 1.0);
    output.uv = float2((position.x + 1.0) * 0.5, 1.0 - ((position.y + 1.0) * 0.5));
    return output;
}
float4 AlphaComposite(float4 destination, float4 source, float vertexAlpha)
{
    float4 modulated = float4(source.rgb, source.a * vertexAlpha);
    return modulated * modulated.a + destination * (1.0 - modulated.a);
}
float4 PSMain(VSOut input) : SV_TARGET
{
    float4 primary = primaryTexture.Sample(sceneSampler, input.uv);
    if(passMode == 1)
        return AlphaComposite(secondaryTexture.Sample(sceneSampler, input.uv), primary, controls.x);
    if(passMode == 2)
    {
        float2 texel = controls.zw;
        const float quarterAlpha = 63.0 / 255.0;
        float4 sampleColor = secondaryTexture.Sample(sceneSampler, input.uv + float2(texel.x, 0.0));
        float4 blurred = float4(sampleColor.rgb, sampleColor.a * quarterAlpha);
        blurred = AlphaComposite(blurred, secondaryTexture.Sample(sceneSampler, input.uv + float2(0.0, texel.y)), quarterAlpha);
        blurred = AlphaComposite(blurred, secondaryTexture.Sample(sceneSampler, input.uv - float2(texel.x, 0.0)), quarterAlpha);
        blurred = AlphaComposite(blurred, secondaryTexture.Sample(sceneSampler, input.uv - float2(0.0, texel.y)), quarterAlpha);
        return AlphaComposite(blurred, primary, controls.y);
    }
    return primary;
}
