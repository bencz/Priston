// Point shadows: each stable light slot owns six texture-array slices, one per
// 90-degree face, at binding 11, drawn from the animated models near the lamp.
// Only the matching emitter is occluded. The stage casts none: its occlusion of
// its lamps is part of its authored vertex light.
layout(binding = 11) uniform sampler2DArray uPointShadowAtlas;

// Animated models (characters, monsters, props) are low-polygon bodies shaded
// with smooth normals. Their own faceted silhouettes and those of other
// animated models would cut hard, pose-dependent edges into that smooth
// shading, so they take no lamp shadows.
bool AnimatedModelReceiver()
{
    return uActorMaterialParameters.z > 0.5;
}

// Share of a lamp's light at a point that the ground around it reflects onto a
// surface of unit normal n, as SkyAmbient reflects the sun: the level ground
// takes the lamp at its incidence from above and reflects it by the ground
// albedo over the lower part of the surface's hemisphere.
float LampGroundBounce(vec3 offset, vec3 n)
{
    float fromAbove = saturate(-offset.y * inversesqrt(max(dot(offset, offset), 1e-12)));
    return uEnvironmentSunlight.w * fromAbove * (0.5 - 0.5 * clamp(n.y, -1.0, 1.0));
}

float PointShadowVisibility(int slot, vec3 offset, vec3 normal)
{
    vec3 a = abs(offset);
    int face;
    vec2 projected;
    vec2 projectedNormal;
    float depth;
    if(a.x >= a.y && a.x >= a.z)
    {
        face = offset.x >= 0.0 ? 0 : 1;
        projected = vec2(offset.x >= 0.0 ? -offset.z : offset.z, offset.y);
        projectedNormal = vec2(offset.x >= 0.0 ? -normal.z : normal.z, normal.y);
        depth = a.x;
    }
    else if(a.y >= a.z)
    {
        face = offset.y >= 0.0 ? 2 : 3;
        projected = vec2(offset.x, offset.y >= 0.0 ? -offset.z : offset.z);
        projectedNormal = vec2(normal.x, offset.y >= 0.0 ? -normal.z : normal.z);
        depth = a.y;
    }
    else
    {
        face = offset.z >= 0.0 ? 4 : 5;
        projected = vec2(offset.z >= 0.0 ? offset.x : -offset.x, offset.y);
        projectedNormal = vec2(offset.z >= 0.0 ? normal.x : -normal.x, normal.y);
        depth = a.z;
    }
    float nearPlane = uPointShadowParameters.z;
    float farPlane = uPointShadowPositionRange[slot].w;
    if(depth <= nearPlane || depth >= farPlane) return 1.0;
    float scale = farPlane / (farPlane - nearPlane);
    float reference = scale * (1.0 - nearPlane / depth) - 0.000002;
    // Perspective depth is affine in face UV for a plane. Compare each PCF
    // texel at its own receiver depth, rather than increasing a global bias
    // until the grazing surface's bands disappear (which detaches contacts).
    float planeDistance = dot(normal, offset);
    vec2 gradient = abs(planeDistance) > 0.00001
        ? -scale * nearPlane / planeDistance * projectedNormal * vec2(2.0, 4.0 * kTargetUvScaleY) : vec2(0.0);
    vec2 uv = NdcToTargetUv(projected / depth);
    int resolution = int(1.0 / uPointShadowParameters.y + 0.5);
    vec2 pixel = uv * float(resolution) - 0.5;
    ivec2 base = ivec2(floor(pixel));
    vec2 fraction = fract(pixel);
    int layer = slot * 6 + face;
    // The 2x2 texels in one gather, read at their shared corner so the footprint is exactly base..base+1 (x the
    // texel at (0, 1), y (1, 1), z (1, 0), w (0, 0)); the clamp-to-edge sampler repeats the border texels as the clamped
    // cells do.
    vec4 depths = textureGather(uPointShadowAtlas, vec3((vec2(base) + 1.0) / float(resolution), float(layer)));
    vec2 low = (vec2(clamp(base, ivec2(0), ivec2(resolution - 1))) + 0.5) / float(resolution) - uv;
    vec2 high = (vec2(clamp(base + 1, ivec2(0), ivec2(resolution - 1))) + 0.5) / float(resolution) - uv;
    vec4 receiverDepths = reference + vec4(dot(gradient, vec2(low.x, high.y)), dot(gradient, high),
        dot(gradient, vec2(high.x, low.y)), dot(gradient, low));
    vec4 lit = vec4(lessThanEqual(receiverDepths, depths));
    vec4 weights = vec4((1.0 - fraction.x) * fraction.y, fraction.x * fraction.y, fraction.x * (1.0 - fraction.y),
        (1.0 - fraction.x) * (1.0 - fraction.y));
    return mix(1.0, dot(lit, weights), uPointShadowStrength[slot]);
}

#include "../shared/LightClusterGrid.h"

// Light clusters (LightClusters.h): the frame's light table in constant
// memory and one 128-bit mask of the lights reaching each cluster.
layout(binding = 19) uniform usamplerBuffer uLightClusterMasks;
struct ClusterLight
{
    vec4 positionRange;
    vec4 color;
    // x shadow slot or -1, y authored-lamp incidence, zw shape.
    vec4 details;
    // The colour as photometric receivers take it (Photometry::PointLightLevel).
    vec4 level;
};
layout(std140, binding = 36) uniform LightClusterTable
{
    ClusterLight uClusterLights[PRISTON_MAX_FRAME_POINT_LIGHTS];
};

struct PointLightSample
{
    vec4 positionRange;
    vec4 color;
    vec3 level;
    int slot;
    bool incidence;
    // x one for photometric falloff, y emitting sphere radius.
    vec2 shape;
};

// The lights reaching this pixel, lowest first: its cluster's mask when the
// view has clusters, otherwise the batch's selected lights.
struct PointLightSet
{
    uvec4 mask;
    int base;
};

PointLightSet PointLights(vec3 relativePosition)
{
    PointLightSet set;
    set.base = 0;
    if(uLightClusterParameters.x <= 0.0)
    {
        set.mask = uvec4((1u << uint(uPointLightParameters.x + 0.5)) - 1u, 0u, 0u, 0u);
        return set;
    }
    vec2 ndc = FragmentNdc(uLightClusterParameters.xy);
    const int columns = PRISTON_LIGHT_CLUSTER_COLUMNS, rows = PRISTON_LIGHT_CLUSTER_ROWS;
    int column = min(int(max((ndc.x * 0.5 + 0.5) * float(columns), 0.0)), columns - 1);
    int row = min(int(max((ndc.y * 0.5 + 0.5) * float(rows), 0.0)), rows - 1);
    float distance = length(relativePosition + ReceiverOrigin() - uCameraPosition.xyz);
    int slice = int(clamp(log(max(distance, PRISTON_LIGHT_CLUSTER_NEAR)) * uLightClusterParameters.z +
        uLightClusterParameters.w, 0.0, float(PRISTON_LIGHT_CLUSTER_SLICES - 1)));
    set.mask = texelFetch(uLightClusterMasks, (slice * rows + row) * columns + column);
    return set;
}

// Removes the set's lowest light into record; false once the set is empty.
bool NextPointLight(inout PointLightSet set, out int record)
{
    while(set.mask.x == 0u)
    {
        if(set.mask.y == 0u && set.mask.z == 0u && set.mask.w == 0u)
            return false;
        set.mask = uvec4(set.mask.yzw, 0u);
        set.base += 32;
    }
    record = set.base + findLSB(set.mask.x);
    set.mask.x &= set.mask.x - 1u;
    return true;
}

// Position and 1/range^2 of a light. A cluster lists every light reaching any
// of its pixels, so most lights are rejected with this read alone.
vec4 PointLightPositionRange(int record)
{
    if(uLightClusterParameters.x > 0.0)
        return uClusterLights[record].positionRange;
    return uPointLightPositionRange[record];
}

// Zero beyond the light's range for both falloffs (PointLightAttenuation).
bool PointLightReaches(vec3 offset, vec4 positionRange)
{
    return dot(offset, offset) * positionRange.w < 1.0;
}

PointLightSample LoadPointLight(vec4 positionRange, int record)
{
    PointLightSample light;
    light.positionRange = positionRange;
    if(uLightClusterParameters.x > 0.0)
    {
        light.color = uClusterLights[record].color;
        light.level = uClusterLights[record].level.rgb;
        vec4 details = uClusterLights[record].details;
        light.slot = int(details.x);
        light.incidence = details.y > 0.5;
        light.shape = details.zw;
    }
    else
    {
        light.color = uPointLightColor[record];
        light.level = uPointLightLevel[record].rgb;
        light.slot = int(uPointLightShadowSlots[record / 4][record % 4]);
        light.incidence = (uint(uPointLightParameters.z) & (1u << uint(record))) != 0u;
        light.shape = uPointLightShape[record].xy;
    }
    return light;
}

// worldDx and worldDy are the screen derivatives of relativePosition, taken
// before any discard.
vec4 EvaluateShadowedPointLights(vec3 relativePosition, vec3 shadingNormal, vec3 worldDx, vec3 worldDy)
{
    vec3 origin = ReceiverOrigin();
    // Effects use distance-only lighting.
    if(uLightClusterParameters.x <= 0.0 && uPointShadowParameters.x <= 0.0 && uPointLightParameters.z <= 0.0)
        return EvaluatePointLights(relativePosition, origin);
    vec3 normal = cross(worldDx, worldDy);
    normal *= inversesqrt(max(dot(normal, normal), 0.00000001));
    vec3 surfaceNormal = SurfaceShadingNormal(worldDx, worldDy, shadingNormal);
    vec4 contribution = vec4(0.0);
    PointLightSet lights = PointLights(relativePosition);
    int record;
    while(NextPointLight(lights, record))
    {
        vec4 positionRange = PointLightPositionRange(record);
        vec3 offset = relativePosition - (positionRange.xyz - origin);
        if(!PointLightReaches(offset, positionRange))
            continue;
        PointLightSample light = LoadPointLight(positionRange, record);
        vec4 lampLight = PointLightContribution(light.color, light.level, offset, light.positionRange.w, light.shape,
            light.incidence);
        float attenuation = 1.0;
        // An animated model also takes the lamp's light reflected off the
        // ground; lamps without incidence already light every side.
        if(light.incidence)
        {
            vec3 toLight = -offset * inversesqrt(max(dot(offset, offset), 1e-12));
            attenuation = ThinSheet() ? ThinSheetIncidence(surfaceNormal, toLight) :
                saturate(dot(surfaceNormal, toLight));
            if(AnimatedModelReceiver())
                attenuation += LampGroundBounce(offset, surfaceNormal);
        }
        if(attenuation > 0.0 && light.slot >= 0 && light.slot < int(uPointShadowParameters.x) &&
            !AnimatedModelReceiver())
            attenuation *= PointShadowVisibility(light.slot, offset, normal);
        contribution += lampLight * attenuation;
    }
    return contribution;
}

vec4 EvaluateShadowedPointLights(vec3 relativePosition, vec3 shadingNormal)
{
    // Keep derivatives in a draw-uniform branch so only clustered or authored
    // lamp incidence or atlas shadows require them.
    if(uLightClusterParameters.x <= 0.0 && uPointShadowParameters.x <= 0.0 && uPointLightParameters.z <= 0.0)
        return EvaluatePointLights(relativePosition, ReceiverOrigin());
    return EvaluateShadowedPointLights(relativePosition, shadingNormal, dFdx(relativePosition),
        ScreenDdy(relativePosition));
}
