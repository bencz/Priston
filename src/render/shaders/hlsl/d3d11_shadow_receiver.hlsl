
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
float2 ShadowReceiverGradient(float3 worldDx, float3 worldDy, float4x4 lightMatrix)
{
    // Preserve small receiver slopes before light-space translation and depth
    // normalization lose their per-pixel difference. D3D shadow UV flips Y.
    float3 dx = mul(float4(worldDx, 0.0f), lightMatrix).xyz * float3(0.5f, -0.5f, 1.0f);
    float3 dy = mul(float4(worldDy, 0.0f), lightMatrix).xyz * float3(0.5f, -0.5f, 1.0f);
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
    // R32_FLOAT comparisons do not clamp the reference automatically. At
    // grazing angles the receiver-plane extrapolation can exceed the far
    // plane; a cleared texel (1) must still mean no occluder.
    return depthMap.SampleCmpLevelZero(shadowSampler, uv + offset,
        saturate(referenceDepth + dot(offset, gradient)));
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
float EvaluateDirectionalShadow(VSOutput input, bool rejectFragment)
{
    if(shadowParameters.w < 0.5f || shadowParameters.x <= 0.0f)
        return 1.0f;
    float3 nearPoint = input.lightPosition0.xyz / input.lightPosition0.w;
    float3 middlePoint = input.lightPosition1.xyz / input.lightPosition1.w;
    float3 farPoint = input.lightPosition2.xyz / input.lightPosition2.w;
    // Evaluate derivatives before the per-pixel cascade branches.
    float3 worldDx = ddx(input.shadowReceiverPosition);
    float3 worldDy = ddy(input.shadowReceiverPosition);
    // Derivatives precede discard; only surviving pixels sample shadows.
    if(rejectFragment) clip(-1.0f);
    float nearCoverage = shadowCascadeCoverage.x;
    float middleCoverage = shadowCascadeCoverage.y;
    float farCoverage = shadowCascadeCoverage.z;
    if(InsideShadowCascade(nearPoint, nearCoverage))
    {
        float visibility = SampleShadowCascade(shadowMap0, nearPoint,
            ShadowReceiverGradient(worldDx, worldDy, lightViewProjection[0]));
        float blend = ShadowCascadeBlend(nearPoint, nearCoverage);
        if(blend > 0.0f && InsideShadowCascade(middlePoint, middleCoverage))
            visibility = lerp(visibility,
                SampleShadowCascade(shadowMap1, middlePoint,
                    ShadowReceiverGradient(worldDx, worldDy, lightViewProjection[1])), blend);
        return visibility;
    }
    if(InsideShadowCascade(middlePoint, middleCoverage))
    {
        float visibility = SampleShadowCascade(shadowMap1, middlePoint,
            ShadowReceiverGradient(worldDx, worldDy, lightViewProjection[1]));
        float blend = ShadowCascadeBlend(middlePoint, middleCoverage);
        if(blend > 0.0f && InsideShadowCascade(farPoint, farCoverage))
            visibility = lerp(visibility,
                SampleShadowCascade(shadowMap2, farPoint,
                    ShadowReceiverGradient(worldDx, worldDy, lightViewProjection[2])), blend);
        return visibility;
    }
    if(InsideShadowCascade(farPoint, farCoverage))
        return lerp(SampleShadowCascade(shadowMap2, farPoint,
            ShadowReceiverGradient(worldDx, worldDy, lightViewProjection[2])), 1.0f,
            ShadowCascadeBlend(farPoint, farCoverage));
    return 1.0f;
}
