
out vec4 fragmentColor;
uniform sampler2D uTexture[8];
uniform sampler2DShadow uShadowMap[3];
centroid in vec4 vDiffuse;
centroid in vec3 vSpecular;
centroid in vec2 vTexCoord[8];
in vec2 vTexCoordCenter[8];
in float vFogAmount;
in vec4 vLightPosition0;
in vec4 vLightPosition1;
in vec4 vLightPosition2;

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

vec2 ShadowReceiverGradient(vec3 projected)
{
    vec3 coordinate = vec3(projected.xy * 0.5 + 0.5, projected.z);
    vec3 dx = dFdx(coordinate);
    vec3 dy = dFdy(coordinate);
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
    return texture(depthMap,
        vec3(uv + offset, referenceDepth + dot(offset, gradient)));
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

float EvaluateDirectionalShadow()
{
    if(uShadowParameters.w < 0.5 || uShadowParameters.x <= 0.0)
        return 1.0;
    vec3 nearPoint = vLightPosition0.xyz / vLightPosition0.w;
    vec3 middlePoint = vLightPosition1.xyz / vLightPosition1.w;
    vec3 farPoint = vLightPosition2.xyz / vLightPosition2.w;
    // Derivatives must be evaluated before divergent cascade branches.
    vec2 nearGradient = ShadowReceiverGradient(nearPoint);
    vec2 middleGradient = ShadowReceiverGradient(middlePoint);
    vec2 farGradient = ShadowReceiverGradient(farPoint);
    float nearCoverage = uShadowCascadeCoverage.x;
    float middleCoverage = uShadowCascadeCoverage.y;
    float farCoverage = uShadowCascadeCoverage.z;
    if(InsideShadowCascade(nearPoint, nearCoverage))
    {
        float visibility = SampleShadowCascade(uShadowMap[0], nearPoint,
            nearGradient);
        float blend = ShadowCascadeBlend(nearPoint, nearCoverage);
        if(blend > 0.0 && InsideShadowCascade(middlePoint, middleCoverage))
            visibility = mix(visibility,
                SampleShadowCascade(uShadowMap[1], middlePoint,
                    middleGradient), blend);
        return visibility;
    }
    if(InsideShadowCascade(middlePoint, middleCoverage))
    {
        float visibility = SampleShadowCascade(uShadowMap[1], middlePoint,
            middleGradient);
        float blend = ShadowCascadeBlend(middlePoint, middleCoverage);
        if(blend > 0.0 && InsideShadowCascade(farPoint, farCoverage))
            visibility = mix(visibility,
                SampleShadowCascade(uShadowMap[2], farPoint, farGradient), blend);
        return visibility;
    }
    if(InsideShadowCascade(farPoint, farCoverage))
        return mix(SampleShadowCascade(uShadowMap[2], farPoint, farGradient), 1.0,
            ShadowCascadeBlend(farPoint, farCoverage));
    return 1.0;
}

vec3 ApplyTextureOperation(float encoded, vec3 textureColor, vec3 currentColor)
{
    int operation = int(encoded + 0.5);
    vec3 result = textureColor * currentColor;
    if(operation == 1) result = textureColor;
    else if(operation == 2) result = currentColor;
    else if(operation == 3) result = textureColor * currentColor * 2.0;
    else if(operation == 4) result = textureColor * currentColor * 4.0;
    else if(operation == 5) result = textureColor + currentColor;
    else if(operation == 6) result = textureColor + currentColor - vec3(0.5);
    else if(operation == 7) result = (textureColor + currentColor - vec3(0.5)) * 2.0;
    else if(operation == 8) result = textureColor - currentColor;
    return clamp(result, vec3(0.0), vec3(1.0));
}

void main()
{
    vec4 color = vDiffuse;
    // SetD3DRendState uses TEXTURE as argument 1 and CURRENT as argument 2.
    // Preserve every operation accepted by the legacy material file contract;
    // alpha remains MODULATE exactly as configured by smRender.
#define APPLY_STAGE(I) if (uTextureStage[I].z > 0.5) { \
        vec4 sampleColor = textureGrad(uTexture[I], vTexCoord[I], \
            dFdx(vTexCoordCenter[I]), dFdy(vTexCoordCenter[I])); \
        color.rgb = ApplyTextureOperation(uTextureStage[I].w, sampleColor.rgb, color.rgb); \
        color.a *= sampleColor.a; }
    APPLY_STAGE(0)
    APPLY_STAGE(1)
    APPLY_STAGE(2)
    APPLY_STAGE(3)
    APPLY_STAGE(4)
    APPLY_STAGE(5)
    APPLY_STAGE(6)
    APPLY_STAGE(7)
#undef APPLY_STAGE
    color.rgb = clamp(color.rgb + vSpecular, 0.0, 1.0);
    float shadow = EvaluateDirectionalShadow();
    color.rgb *= mix(1.0, shadow, clamp(uShadowParameters.x, 0.0, 1.0));
    if (color.a < uAlphaRef)
    {
        discard;
    }
    color.rgb = mix(color.rgb, uFogColor.rgb, vFogAmount);
    fragmentColor = color;
}
