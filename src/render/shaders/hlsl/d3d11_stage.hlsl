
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
