// Each stable light slot owns one 3x2 texture-array layer, with six 90-degree
// faces. Only the contribution of the matching emitter is occluded.
float PointShadowVisibility(int slot, float3 offset, float3 normal)
{
    float3 a = abs(offset);
    int face;
    float2 projected;
    float2 projectedNormal;
    float depth;
    if(a.x >= a.y && a.x >= a.z)
    {
        face = offset.x >= 0.0f ? 0 : 1;
        projected = float2(offset.x >= 0.0f ? -offset.z : offset.z, offset.y);
        projectedNormal = float2(offset.x >= 0.0f ? -normal.z : normal.z, normal.y);
        depth = a.x;
    }
    else if(a.y >= a.z)
    {
        face = offset.y >= 0.0f ? 2 : 3;
        projected = float2(offset.x, offset.y >= 0.0f ? -offset.z : offset.z);
        projectedNormal = float2(normal.x, offset.y >= 0.0f ? -normal.z : normal.z);
        depth = a.y;
    }
    else
    {
        face = offset.z >= 0.0f ? 4 : 5;
        projected = float2(offset.z >= 0.0f ? offset.x : -offset.x, offset.y);
        projectedNormal = float2(offset.z >= 0.0f ? normal.x : -normal.x, normal.y);
        depth = a.z;
    }
    float nearPlane = pointShadowParameters.z;
    float farPlane = pointShadowPositionRange[slot].w;
    if(depth <= nearPlane || depth >= farPlane) return 1.0f;
    float scale = farPlane / (farPlane - nearPlane);
    float reference = scale * (1.0f - nearPlane / depth) - 0.000002f;
    // Perspective depth is affine in face UV for a plane. Compare each PCF
    // texel at its own receiver depth, rather than increasing a global bias
    // until the grazing surface's bands disappear (which detaches contacts).
    float planeDistance = dot(normal, offset);
    float2 gradient = abs(planeDistance) > 0.00001f
        ? -scale * nearPlane / planeDistance * projectedNormal * float2(2.0f, -2.0f) : 0.0f;
    float2 uv = projected / depth * float2(0.5f, -0.5f) + 0.5f;
    int resolution = (int)(1.0f / pointShadowParameters.y + 0.5f);
    float2 pixel = uv * resolution - 0.5f;
    int2 base = (int2)floor(pixel);
    float2 fraction = frac(pixel);
    int2 origin = int2(face % 3, face / 3) * resolution;
    float visibility = 0.0f;
    [unroll] for(int y = 0; y < 2; ++y)
    [unroll] for(int x = 0; x < 2; ++x)
    {
        int2 cell = clamp(base + int2(x, y), int2(0, 0), int2(resolution - 1, resolution - 1));
        int2 texel = origin + cell;
        float receiverDepth = reference + dot(gradient, (float2(cell) + 0.5f) / resolution - uv);
        float weight = (x ? fraction.x : 1.0f - fraction.x) * (y ? fraction.y : 1.0f - fraction.y);
        visibility += (receiverDepth <= pointShadowAtlas.Load(int4(texel, slot, 0)) ? 1.0f : 0.0f) * weight;
    }
    return lerp(1.0f, visibility, pointShadowStrength[slot / 4][slot % 4]);
}

float4 EvaluateShadowedPointLights(float3 relativePosition, float3 shadingNormal)
{
    // Effects use distance-only lighting. Derivatives and normalization are
    // needed only for authored lamp incidence or a resident shadow atlas.
    // This condition is uniform per draw, keeping derivatives well-defined.
    [branch] if(pointShadowParameters.x <= 0.0f && pointLightParameters.z <= 0.0f)
        return EvaluatePointLights(relativePosition, shadowReceiverOrigin);
    float3 worldDx = ddx(relativePosition), worldDy = ddy(relativePosition);
    float3 normal = cross(worldDx, worldDy);
    normal *= rsqrt(max(dot(normal, normal), 0.00000001f));
    float3 surfaceNormal = SurfaceShadingNormal(worldDx, worldDy, shadingNormal);
    float4 contribution = 0.0f;
    for(int i = 0; i < 8; ++i)
    {
        if(i >= (int)(pointLightParameters.x + 0.5f)) break;
        float3 offset = relativePosition - (pointLightPositionRange[i].xyz - shadowReceiverOrigin);
        float attenuation = max(1.0f - dot(offset, offset) * pointLightPositionRange[i].w, 0.0f);
        if(((uint)pointLightParameters.z & (1u << i)) != 0)
            attenuation *= saturate(dot(surfaceNormal, -offset) * rsqrt(max(dot(offset, offset), 1e-12f)));
        int slot = (int)pointLightShadowSlots[i / 4][i % 4];
        float visibility = 1.0f;
        if(attenuation > 0.0f && slot >= 0 && slot < (int)pointShadowParameters.x)
            visibility = PointShadowVisibility(slot, offset, normal);
        attenuation *= visibility;
        contribution += pointLightColor[i] * attenuation;
    }
    return contribution;
}
