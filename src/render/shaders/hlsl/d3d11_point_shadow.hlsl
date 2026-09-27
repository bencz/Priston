// Each stable light slot owns six texture-array slices, one per 90-degree face.
// Only the contribution of the matching emitter is occluded.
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
    int layer = slot * 6 + face;
    float visibility = 0.0f;
    [unroll] for(int y = 0; y < 2; ++y)
    [unroll] for(int x = 0; x < 2; ++x)
    {
        int2 cell = clamp(base + int2(x, y), int2(0, 0), int2(resolution - 1, resolution - 1));
        float receiverDepth = reference + dot(gradient, (float2(cell) + 0.5f) / resolution - uv);
        float weight = (x ? fraction.x : 1.0f - fraction.x) * (y ? fraction.y : 1.0f - fraction.y);
        visibility += (receiverDepth <= pointShadowAtlas.Load(int4(cell, layer, 0)) ? 1.0f : 0.0f) * weight;
    }
    return lerp(1.0f, visibility, pointShadowStrength[slot / 4][slot % 4]);
}

Buffer<uint> lightClusterData : register(t15);

// Layout of lightClusterData (LightClusters.h): cluster records, a fixed
// 128-light table of twelve words, then the per-cluster light indices.
static const uint kLightTableStart = 16u * 9u * 24u;
static const uint kLightListStart = kLightTableStart + 128u * 12u;

struct PointLightSample
{
    float4 positionRange;
    float4 color;
    int slot;
    bool incidence;
};

// First index and count of the lights reaching this pixel: its cluster's list
// when the view has clusters, otherwise the batch's selected lights.
uint2 PointLightRange(float2 pixel, float3 relativePosition)
{
    if(lightClusterParameters.x <= 0.0f) return uint2(0u, (uint)(pointLightParameters.x + 0.5f));
    float2 ndc = float2(pixel.x / lightClusterParameters.x * 2.0f - 1.0f, 1.0f - pixel.y / lightClusterParameters.y * 2.0f);
    uint column = min((uint)max((ndc.x * 0.5f + 0.5f) * 16.0f, 0.0f), 15u);
    uint row = min((uint)max((ndc.y * 0.5f + 0.5f) * 9.0f, 0.0f), 8u);
    float distance = length(relativePosition + shadowReceiverOrigin - cameraPosition.xyz);
    uint slice = (uint)clamp(log(max(distance, 32.0f)) * lightClusterParameters.z + lightClusterParameters.w, 0.0f, 23.0f);
    uint record = lightClusterData[(slice * 9u + row) * 16u + column];
    return uint2(record >> 8, record & 255u);
}

PointLightSample LoadPointLight(uint2 range, uint k)
{
    PointLightSample light;
    if(lightClusterParameters.x > 0.0f)
    {
        uint base = kLightTableStart + lightClusterData[kLightListStart + range.x + k] * 12u;
        light.positionRange = asfloat(uint4(lightClusterData[base], lightClusterData[base + 1u],
            lightClusterData[base + 2u], lightClusterData[base + 3u]));
        light.color = asfloat(uint4(lightClusterData[base + 4u], lightClusterData[base + 5u],
            lightClusterData[base + 6u], lightClusterData[base + 7u]));
        light.slot = (int)asfloat(lightClusterData[base + 8u]);
        light.incidence = asfloat(lightClusterData[base + 9u]) > 0.5f;
    }
    else
    {
        light.positionRange = pointLightPositionRange[k];
        light.color = pointLightColor[k];
        light.slot = (int)pointLightShadowSlots[k / 4u][k % 4u];
        light.incidence = ((uint)pointLightParameters.z & (1u << k)) != 0u;
    }
    return light;
}

float4 EvaluateShadowedPointLights(float3 relativePosition, float3 shadingNormal, float2 pixel)
{
    // Effects use distance-only lighting. Derivatives and normalization are
    // needed only for clustered or authored lamp incidence or a resident shadow
    // atlas. This condition is uniform per draw, keeping derivatives well-defined.
    [branch] if(lightClusterParameters.x <= 0.0f && pointShadowParameters.x <= 0.0f && pointLightParameters.z <= 0.0f)
        return EvaluatePointLights(relativePosition, shadowReceiverOrigin);
    float3 worldDx = ddx(relativePosition), worldDy = ddy(relativePosition);
    float3 normal = cross(worldDx, worldDy);
    normal *= rsqrt(max(dot(normal, normal), 0.00000001f));
    float3 surfaceNormal = SurfaceShadingNormal(worldDx, worldDy, shadingNormal);
    float4 contribution = 0.0f;
    uint2 range = PointLightRange(pixel, relativePosition);
    [loop] for(uint k = 0u; k < range.y; ++k)
    {
        PointLightSample light = LoadPointLight(range, k);
        float3 offset = relativePosition - (light.positionRange.xyz - shadowReceiverOrigin);
        float attenuation = max(1.0f - dot(offset, offset) * light.positionRange.w, 0.0f);
        if(light.incidence)
            attenuation *= saturate(dot(surfaceNormal, -offset) * rsqrt(max(dot(offset, offset), 1e-12f)));
        float visibility = 1.0f;
        if(attenuation > 0.0f && light.slot >= 0 && light.slot < (int)pointShadowParameters.x)
            visibility = PointShadowVisibility(light.slot, offset, normal);
        attenuation *= visibility;
        contribution += light.color * attenuation;
    }
    return contribution;
}
