
bool InsideShadowCascade(vec3 projected, float coverage)
{
    return max(abs(projected.x), abs(projected.y)) < coverage &&
        projected.z >= 0.0 && projected.z <= 1.0;
}

float ShadowCascadeBlend(vec3 projected, float coverage)
{
    float width = max(uShadowCascadeCoverage.w, 0.001);
    return smoothstep(max(coverage - width, 0.0), coverage,
        max(abs(projected.x), abs(projected.y)));
}

vec2 ShadowReceiverGradient(vec3 worldDx, vec3 worldDy, mat4 lightMatrix)
{
    // Differentiate local world position, then transform the differentials.
    // Differencing already translated/normalized shadow depth loses the slope
    // when its change per screen pixel is smaller than a float ULP near 0.5.
    vec3 dx = (lightMatrix * vec4(worldDx, 0.0)).xyz * vec3(0.5, 0.5, 1.0);
    vec3 dy = (lightMatrix * vec4(worldDy, 0.0)).xyz * vec3(0.5, 0.5, 1.0);
    // Normalize before testing the Jacobian. An absolute cutoff makes slope
    // compensation disappear as cascade scale or screen resolution changes.
    float derivativeScale = max(max(abs(dx.x), abs(dx.y)),
        max(abs(dy.x), abs(dy.y)));
    dx /= max(derivativeScale, 1e-20);
    dy /= max(derivativeScale, 1e-20);
    float determinant = dx.x * dy.y - dx.y * dy.x;
    if(abs(determinant) < 0.000001)
        return vec2(0.0);
    return vec2(dy.y * dx.z - dx.y * dy.z,
        dx.x * dy.z - dy.x * dx.z) / determinant;
}

float CompareShadow(sampler2DShadow depthMap, vec2 uv, float referenceDepth,
    vec2 gradient, vec2 offset)
{
    return textureLod(depthMap,
        vec3(uv + offset, clamp(referenceDepth + dot(offset, gradient), 0.0, 1.0)), 0.0);
}

float SampleShadowCascade(sampler2DShadow depthMap, vec3 projected,
    vec2 gradient)
{
    // Reconstruct a continuous 5x5 tent from nine bilinear comparison fetches.
    // Filtering comparison results preserves narrow alpha-cutout occluders;
    // averaging stored depths can erase them as the sampling grid moves.
    float texel = max(uShadowParameters.z, 0.0000001);
    vec2 uv = projected.xy * 0.5 + 0.5;
    vec2 grid = uv / texel - 0.5;
    vec2 fraction = grid - floor(grid);
    vec2 base = (floor(grid) + 0.5) * texel;
    vec3 weightX = vec3(3.0 - 2.0 * fraction.x, 5.0,
        1.0 + 2.0 * fraction.x);
    vec3 weightY = vec3(3.0 - 2.0 * fraction.y, 5.0,
        1.0 + 2.0 * fraction.y);
    vec3 offsetX = vec3(-2.0 + (2.0 - fraction.x) / weightX.x,
        (2.0 + fraction.x) / 5.0, 2.0 + fraction.x / weightX.z);
    vec3 offsetY = vec3(-2.0 + (2.0 - fraction.y) / weightY.x,
        (2.0 + fraction.y) / 5.0, 2.0 + fraction.y / weightY.z);
    float referenceDepth = projected.z - max(uShadowParameters.y, 0.0);
    referenceDepth -= texel * (abs(gradient.x) + abs(gradient.y));
    float visibility = 0.0;
    visibility += weightX.x * weightY.x * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.x, offsetY.x) * texel - uv);
    visibility += weightX.y * weightY.x * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.y, offsetY.x) * texel - uv);
    visibility += weightX.z * weightY.x * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.z, offsetY.x) * texel - uv);
    visibility += weightX.x * weightY.y * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.x, offsetY.y) * texel - uv);
    visibility += weightX.y * weightY.y * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.y, offsetY.y) * texel - uv);
    visibility += weightX.z * weightY.y * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.z, offsetY.y) * texel - uv);
    visibility += weightX.x * weightY.z * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.x, offsetY.z) * texel - uv);
    visibility += weightX.y * weightY.z * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.y, offsetY.z) * texel - uv);
    visibility += weightX.z * weightY.z * CompareShadow(depthMap, uv,
        referenceDepth, gradient, base + vec2(offsetX.z, offsetY.z) * texel - uv);
    return visibility / 81.0;
}

float EvaluateDirectionalShadow(bool rejectFragment)
{
    if(uShadowParameters.w < 0.5 || uShadowParameters.x <= 0.0)
        return 1.0;
    vec3 nearPoint = vLightPosition0.xyz / vLightPosition0.w;
    vec3 middlePoint = vLightPosition1.xyz / vLightPosition1.w;
    vec3 farPoint = vLightPosition2.xyz / vLightPosition2.w;
    // Derivatives must be evaluated before divergent cascade branches.
    vec3 worldDx = dFdx(vShadowReceiverPosition);
    vec3 worldDy = dFdy(vShadowReceiverPosition);
    // Derivatives are ready; rejected cutouts need no comparison fetches.
    if(rejectFragment) discard;
    float nearCoverage = uShadowCascadeCoverage.x;
    float middleCoverage = uShadowCascadeCoverage.y;
    float farCoverage = uShadowCascadeCoverage.z;
    if(InsideShadowCascade(nearPoint, nearCoverage))
    {
        float visibility = SampleShadowCascade(uShadowMap[0], nearPoint,
            ShadowReceiverGradient(worldDx, worldDy, uLightViewProjection[0]));
        float blend = ShadowCascadeBlend(nearPoint, nearCoverage);
        if(blend > 0.0 && InsideShadowCascade(middlePoint, middleCoverage))
            visibility = mix(visibility,
                SampleShadowCascade(uShadowMap[1], middlePoint,
                    ShadowReceiverGradient(worldDx, worldDy, uLightViewProjection[1])), blend);
        return visibility;
    }
    if(InsideShadowCascade(middlePoint, middleCoverage))
    {
        float visibility = SampleShadowCascade(uShadowMap[1], middlePoint,
            ShadowReceiverGradient(worldDx, worldDy, uLightViewProjection[1]));
        float blend = ShadowCascadeBlend(middlePoint, middleCoverage);
        if(blend > 0.0 && InsideShadowCascade(farPoint, farCoverage))
            visibility = mix(visibility,
                SampleShadowCascade(uShadowMap[2], farPoint,
                    ShadowReceiverGradient(worldDx, worldDy, uLightViewProjection[2])), blend);
        return visibility;
    }
    if(InsideShadowCascade(farPoint, farCoverage))
        return mix(SampleShadowCascade(uShadowMap[2], farPoint,
            ShadowReceiverGradient(worldDx, worldDy, uLightViewProjection[2])), 1.0,
            ShadowCascadeBlend(farPoint, farCoverage));
    return 1.0;
}
