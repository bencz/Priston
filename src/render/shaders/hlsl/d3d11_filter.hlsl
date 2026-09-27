Texture2D primaryTexture : register(t0);
Texture2D secondaryTexture : register(t1);
Texture2D bloomTexture : register(t2);
Texture2D adaptationTexture : register(t3);
SamplerState sceneSampler : register(s0);
cbuffer FilterConstants : register(b0)
{
    // x motion alpha, y bright-contrast alpha, zw reciprocal scene size.
    float4 controls;
    int passMode;
    float3 padding;
    // xy texel size of the primary texture.
    float4 sourceTexel;
    // x exposure, y shoulder start, z bloom weight per level, w bright-contrast enabled.
    float4 toneParameters;
    // x threshold, y knee.
    float4 bloomParameters;
    // Eye adaptation: x short and y long blend per frame (1 resets), z minimum and
    // w maximum exposure factor; w zero disables it.
    float4 adaptParameters;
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
float4 BrightContrast(float4 primary, float2 uv)
{
    float2 texel = controls.zw;
    const float quarterAlpha = 63.0 / 255.0;
    float4 sampleColor = secondaryTexture.Sample(sceneSampler, uv + float2(texel.x, 0.0));
    float4 blurred = float4(sampleColor.rgb, sampleColor.a * quarterAlpha);
    blurred = AlphaComposite(blurred, secondaryTexture.Sample(sceneSampler, uv + float2(0.0, texel.y)), quarterAlpha);
    blurred = AlphaComposite(blurred, secondaryTexture.Sample(sceneSampler, uv - float2(texel.x, 0.0)), quarterAlpha);
    blurred = AlphaComposite(blurred, secondaryTexture.Sample(sceneSampler, uv - float2(0.0, texel.y)), quarterAlpha);
    return AlphaComposite(blurred, primary, controls.y);
}
float3 Tap(float2 uv, float2 offset)
{
    return max(primaryTexture.Sample(sceneSampler, uv + offset * sourceTexel.xy).rgb, 0.0);
}
float KarisWeight(float3 color)
{
    return 1.0 / (1.0 + dot(color, float3(0.2126, 0.7152, 0.0722)));
}
// 13-tap box downsample; the first bloom level weights each 2x2 group by its
// inverse luma so isolated overbright texels cannot flicker.
float3 Downsample(float2 uv, bool karis)
{
    float3 a = Tap(uv, float2(-2, -2)), b = Tap(uv, float2(0, -2)), c = Tap(uv, float2(2, -2));
    float3 d = Tap(uv, float2(-1, -1)), e = Tap(uv, float2(1, -1));
    float3 f = Tap(uv, float2(-2, 0)), g = Tap(uv, float2(0, 0)), h = Tap(uv, float2(2, 0));
    float3 i = Tap(uv, float2(-1, 1)), j = Tap(uv, float2(1, 1));
    float3 k = Tap(uv, float2(-2, 2)), l = Tap(uv, float2(0, 2)), m = Tap(uv, float2(2, 2));
    float3 groups[5] = { (d + e + i + j) * 0.25, (a + b + f + g) * 0.25, (b + c + g + h) * 0.25,
        (f + g + k + l) * 0.25, (g + h + l + m) * 0.25 };
    float weights[5] = { 0.5, 0.125, 0.125, 0.125, 0.125 };
    float3 result = 0.0;
    float total = 0.0;
    [unroll] for(int index = 0; index < 5; ++index)
    {
        float weight = weights[index] * (karis ? KarisWeight(groups[index]) : 1.0);
        result += groups[index] * weight;
        total += weight;
    }
    return result / total;
}
float3 Prefilter(float3 color)
{
    float peak = max(color.r, max(color.g, color.b));
    float knee = max(bloomParameters.y, 0.00001);
    float soft = clamp(peak - bloomParameters.x + knee, 0.0, 2.0 * knee);
    soft = soft * soft / (4.0 * knee);
    return color * (max(soft, peak - bloomParameters.x) / max(peak, 0.00001));
}
float3 Upsample(float2 uv)
{
    float3 result = Tap(uv, float2(0, 0)) * 4.0;
    result += (Tap(uv, float2(-1, 0)) + Tap(uv, float2(1, 0)) + Tap(uv, float2(0, -1)) + Tap(uv, float2(0, 1))) * 2.0;
    result += Tap(uv, float2(-1, -1)) + Tap(uv, float2(1, -1)) + Tap(uv, float2(-1, 1)) + Tap(uv, float2(1, 1));
    return result / 16.0;
}
// Mean log luminance of the display-encoded scene; xy of sourceTexel is the
// source texel, zw the destination texel. Four bilinear taps average a 4x4 block.
float LogLuminance(float2 uv)
{
    float2 offset = sourceTexel.zw * 0.25;
    float total = 0.0;
    [unroll] for(int y = -1; y <= 1; y += 2)
    [unroll] for(int x = -1; x <= 1; x += 2)
        total += log(max(dot(max(primaryTexture.Sample(sceneSampler, uv + float2(x, y) * offset).rgb, 0.0),
            float3(0.2126, 0.7152, 0.0722)), 0.0001));
    return total * 0.25;
}
float AverageQuarter(float2 uv)
{
    float2 offset = sourceTexel.zw * 0.25;
    float total = 0.0;
    [unroll] for(int y = -1; y <= 1; y += 2)
    [unroll] for(int x = -1; x <= 1; x += 2)
        total += primaryTexture.Sample(sceneSampler, uv + float2(x, y) * offset).r;
    return total * 0.25;
}
// Mirrors EyeAdaptationExposure in render/shared/HdrComposition.h.
float AdaptationExposure()
{
    if(adaptParameters.w <= 0.0) return 1.0;
    float2 adapted = adaptationTexture.Load(int3(0, 0, 0)).rg;
    return clamp(exp(adapted.y - adapted.x), adaptParameters.z, adaptParameters.w);
}
// Mirrors ToneMapColor in render/shared/HdrComposition.h.
float3 ToneMap(float3 color)
{
    color = max(color * toneParameters.x * AdaptationExposure(), 0.0);
    float peak = max(color.r, max(color.g, color.b));
    float start = saturate(toneParameters.y);
    if(peak <= start)
        return color;
    if(start >= 1.0)
        return min(color, 1.0);
    float range = 1.0 - start;
    float excess = peak - start;
    float compressed = range > 0.0 ? start + range * excess / (excess + range) : 1.0;
    float blend = 1.0 - 1.0 / (0.15 * (peak - compressed) + 1.0);
    return lerp(color * (compressed / peak), compressed.xxx, blend);
}
float4 PSMain(VSOut input) : SV_TARGET
{
    if(passMode == 3)
        return float4(Prefilter(Downsample(input.uv, true)), 1.0);
    if(passMode == 4)
        return float4(Downsample(input.uv, false), 1.0);
    if(passMode == 5)
        return float4(Upsample(input.uv), 1.0);
    if(passMode == 7)
        return float4(LogLuminance(input.uv), 0.0, 0.0, 1.0);
    if(passMode == 8)
        return float4(AverageQuarter(input.uv), 0.0, 0.0, 1.0);
    if(passMode == 9)
    {
        float current = primaryTexture.Load(int3(0, 0, 0)).r;
        float2 previous = secondaryTexture.Load(int3(0, 0, 0)).rg;
        return float4(lerp(previous.x, current, adaptParameters.x), lerp(previous.y, current, adaptParameters.y), 0.0, 1.0);
    }
    float4 primary = primaryTexture.Sample(sceneSampler, input.uv);
    if(passMode == 1)
        return AlphaComposite(secondaryTexture.Sample(sceneSampler, input.uv), primary, controls.x);
    if(passMode == 6)
    {
        float4 basis = toneParameters.w > 0.5 ? BrightContrast(primary, input.uv) : primary;
        float3 bloom = toneParameters.z > 0.0 ? bloomTexture.Sample(sceneSampler, input.uv).rgb * toneParameters.z : 0.0;
        return float4(ToneMap(basis.rgb + bloom), basis.a);
    }
    return primary;
}
