
// Near and middle selection is light-space XY only: casters inside an inner
// cascade's core are culled from the outer maps, so an inner receiver must never
// fall through to them. Out-of-range depth clamps to the map's depth range.
bool InsideShadowCascadeXY(float3 projected, float coverage)
{
    return max(abs(projected.x), abs(projected.y)) < coverage;
}
bool InsideShadowCascade(float3 projected, float coverage)
{
    return InsideShadowCascadeXY(projected, coverage) && projected.z >= 0.0f && projected.z <= 1.0f;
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
// Gather order is lower-left, lower-right, upper-right, upper-left.
// The fallback preserves the same comparisons on hardware without gather.
float4 ShadowDepthQuad(Texture2D<float> depthMap, float2 corner, float texel)
{
#ifdef PRISTON_SHADOW_GATHER
    return depthMap.Gather(shadowSampler, corner);
#else
    float halfTexel = 0.5f * texel;
    return float4(
        depthMap.SampleLevel(shadowSampler, corner + float2(-halfTexel, halfTexel), 0).r,
        depthMap.SampleLevel(shadowSampler, corner + float2(halfTexel, halfTexel), 0).r,
        depthMap.SampleLevel(shadowSampler, corner + float2(halfTexel, -halfTexel), 0).r,
        depthMap.SampleLevel(shadowSampler, corner + float2(-halfTexel, -halfTexel), 0).r);
#endif
}
float SampleShadowCascade(Texture2D<float> depthMap, float3 projected, float2 gradient, float cascadeTexel)
{
    float texel = max(cascadeTexel, 0.0000001f);
    float2 uv = float2(projected.x * 0.5f + 0.5f, -projected.y * 0.5f + 0.5f);
    float2 grid = uv / texel - 0.5f;
    float2 fraction = grid - floor(grid);
    float2 base = floor(grid);
    float referenceDepth = projected.z - max(shadowParameters.y, 0.0f);
    float visibility = 0.0f;
    // The continuous 5x5 tent spans 6x6 texel centers between grid positions.
    // Nine gathers retain all 36 comparisons. Each texel needs its own plane
    // depth: one reference for a bilinear quartet erases grazing contacts and
    // introduces bands as the light moves. No slope-sized receiver bias.
    [unroll] for(int y = -2; y <= 2; y += 2)
    {
        [unroll] for(int x = -2; x <= 2; x += 2)
        {
            float4 dx = float4(x, x + 1, x + 1, x) - fraction.x;
            float4 dy = float4(y + 1, y + 1, y, y) - fraction.y;
            float4 weights = max(3.0f - abs(dx), 0.0f) * max(3.0f - abs(dy), 0.0f);
            float4 depths = ShadowDepthQuad(depthMap, (base + float2(x + 1, y + 1)) * texel, texel);
            float4 references = saturate(referenceDepth + texel * (dx * gradient.x + dy * gradient.y));
            visibility += dot(weights, float4(references <= depths));
        }
    }
    return visibility / 81.0f;
}
// The far cascade's continuous 3x3 tent spans 4x4 texel centers: four gathers
// and sixteen comparisons, each at its own receiver-plane depth. At the far map's
// half density its penumbra stays close to the 5x5 tent of a full-density map.
float SampleShadowCascadeCompact(Texture2D<float> depthMap, float3 projected, float2 gradient, float cascadeTexel)
{
    float texel = max(cascadeTexel, 0.0000001f);
    float2 uv = float2(projected.x * 0.5f + 0.5f, -projected.y * 0.5f + 0.5f);
    float2 grid = uv / texel - 0.5f;
    float2 fraction = grid - floor(grid);
    float2 base = floor(grid);
    float referenceDepth = projected.z - max(shadowParameters.y, 0.0f);
    float visibility = 0.0f;
    [unroll] for(int y = -1; y <= 1; y += 2)
    {
        [unroll] for(int x = -1; x <= 1; x += 2)
        {
            float4 dx = float4(x, x + 1, x + 1, x) - fraction.x;
            float4 dy = float4(y + 1, y + 1, y, y) - fraction.y;
            float4 weights = max(2.0f - abs(dx), 0.0f) * max(2.0f - abs(dy), 0.0f);
            float4 depths = ShadowDepthQuad(depthMap, (base + float2(x + 1, y + 1)) * texel, texel);
            float4 references = saturate(referenceDepth + texel * (dx * gradient.x + dy * gradient.y));
            visibility += dot(weights, float4(references <= depths));
        }
    }
    return visibility / 16.0f;
}
float3 SurfaceShadingNormal(float3 worldDx, float3 worldDy, float3 shadingNormal)
{
    // Face the geometric normal toward the camera. Screen Y is down in D3D.
    float3 normal = cross(worldDx, worldDy);
    if(dot(shadingNormal, shadingNormal) > 1e-12f)
        normal = dot(shadingNormal, normal) < 0.0f ? -shadingNormal : shadingNormal;
    return normal * rsqrt(max(dot(normal, normal), 1e-30f));
}
float ShadowReceiverFacing(float3 worldDx, float3 worldDy, float3 shadingNormal, float4x4 lightMatrix)
{
    float3 normal = SurfaceShadingNormal(worldDx, worldDy, shadingNormal);
    float3 toLight = environmentAmbient.w > 0.5f ? environmentToSun.xyz :
        -float3(lightMatrix[0][2], lightMatrix[1][2], lightMatrix[2][2]);
    float normalLength2 = dot(normal, normal);
    float lightLength2 = dot(toLight, toLight);
    if(normalLength2 < 1e-30 || lightLength2 < 1e-30)
        return 1.0;
    float cosine = dot(normal, toLight) * rsqrt(normalLength2) * rsqrt(lightLength2);
    // Authored smooth normals control incidence; geometric derivatives remain
    // exclusively responsible for receiver-plane depth correction.
    return saturate(cosine);
}
float DirectionalShadowTerm(VSOutput input, bool rejectFragment, bool applyIncidence,
    out float uncoveredValue)
{
    uncoveredValue = 1.0f;
    bool hasShadows = shadowParameters.w >= 0.5f && shadowParameters.x > 0.0f;
    if(!hasShadows && environmentAmbient.w <= 0.5f)
        return 1.0f;
    // Evaluate derivatives before the per-pixel cascade branches.
    float3 worldDx = ddx(input.shadowReceiverPosition);
    float3 worldDy = ddy(input.shadowReceiverPosition);
    // Derivatives precede discard; only surviving pixels sample shadows.
    if(rejectFragment) clip(-1.0f);
    float facing = applyIncidence ? ShadowReceiverFacing(worldDx, worldDy, input.shadingNormal, lightViewProjection[0]) : 1.0f;
    uncoveredValue = environmentAmbient.w > 0.5f ? facing : 1.0f;
    if(!hasShadows) return facing;
    float3 nearPoint = input.lightPosition0.xyz / input.lightPosition0.w;
    float3 middlePoint = input.lightPosition1.xyz / input.lightPosition1.w;
    float3 farPoint = input.lightPosition2.xyz / input.lightPosition2.w;
    float uncovered = environmentAmbient.w > 0.5f ? facing : 1.0f;
    float nearCoverage = shadowCascadeCoverage.x;
    float middleCoverage = shadowCascadeCoverage.y;
    float farCoverage = shadowCascadeCoverage.z;
    if(InsideShadowCascadeXY(nearPoint, nearCoverage))
    {
        // Incidence already makes this receiver fully unlit. Skip all PCF
        // fetches, but only inside coverage (the far edge still fades to lit).
        if(facing <= 0.0f)
            return 0.0f;
        float visibility = SampleShadowCascade(shadowMap0, nearPoint,
            ShadowReceiverGradient(worldDx, worldDy, lightViewProjection[0]), shadowCascadeTexel.x);
        float blend = ShadowCascadeBlend(nearPoint, nearCoverage);
        if(blend > 0.0f && InsideShadowCascade(middlePoint, middleCoverage))
            visibility = lerp(visibility,
                SampleShadowCascade(shadowMap1, middlePoint,
                    ShadowReceiverGradient(worldDx, worldDy, lightViewProjection[1]), shadowCascadeTexel.y), blend);
        return visibility * facing;
    }
    if(InsideShadowCascadeXY(middlePoint, middleCoverage))
    {
        if(facing <= 0.0f)
            return 0.0f;
        float visibility = SampleShadowCascade(shadowMap1, middlePoint,
            ShadowReceiverGradient(worldDx, worldDy, lightViewProjection[1]), shadowCascadeTexel.y);
        float blend = ShadowCascadeBlend(middlePoint, middleCoverage);
        if(blend > 0.0f && InsideShadowCascade(farPoint, farCoverage))
            visibility = lerp(visibility,
                SampleShadowCascadeCompact(shadowMap2, farPoint,
                    ShadowReceiverGradient(worldDx, worldDy, lightViewProjection[2]), shadowCascadeTexel.z), blend);
        return visibility * facing;
    }
    if(InsideShadowCascade(farPoint, farCoverage))
    {
        if(facing <= 0.0f)
            return uncovered * ShadowCascadeBlend(farPoint, farCoverage);
        return lerp(SampleShadowCascadeCompact(shadowMap2, farPoint,
            ShadowReceiverGradient(worldDx, worldDy, lightViewProjection[2]), shadowCascadeTexel.z) * facing, uncovered,
            ShadowCascadeBlend(farPoint, farCoverage));
    }
    return uncovered;
}

// Environment receivers fade occlusion by the opacity in shadowParameters.x;
// legacy receivers apply it as strength at their call site.
float EvaluateDirectionalShadowCore(VSOutput input, bool rejectFragment, bool applyIncidence)
{
    float uncovered;
    float shadow = DirectionalShadowTerm(input, rejectFragment, applyIncidence, uncovered);
    float opacity = saturate(shadowParameters.x);
    return environmentAmbient.w > 0.5f && opacity < 1.0f ? lerp(uncovered, shadow, opacity) : shadow;
}

float EvaluateDirectionalShadow(VSOutput input, bool rejectFragment)
{
    return EvaluateDirectionalShadowCore(input, rejectFragment, true);
}
