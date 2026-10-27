// Directional shadow receivers. Binding 27 holds the near, middle and far
// cascade depth maps unfiltered, compared texel by texel; binding 8 the same
// maps with a comparison sampler (four comparisons filtered bilinearly), for
// wide penumbrae.
layout(binding = 8) uniform sampler2DShadow uShadowMap[3];
layout(binding = 27) uniform sampler2D uShadowDepth[3];
#ifdef PRISTON_RAY_QUERY
#include "ray_scene.glsl"
#endif
// The clouds' shadow map around the camera (atmosphere.frag): the share of
// the direct light they let through to the ground, at the frame's strength;
// beyond it, none is cast.
layout(binding = 26) uniform sampler2D uCloudShadowMap;

float CloudShadow()
{
    if(uCloudShadow.x <= 0.0 || uEnvironmentAmbient.w <= 0.5)
        return 1.0;
    vec2 world = vShadowReceiverPosition.xz + ReceiverOrigin().xz;
    vec2 uv = (world - uCloudShadow.yz) / uCloudShadow.x + 0.5;
    vec2 inside = clamp(min(uv, 1.0 - uv) * 20.0, 0.0, 1.0);
    return mix(1.0, textureLod(uCloudShadowMap, uv, 0.0).r, inside.x * inside.y * uCloudShadow.w);
}

// Near and middle selection is light-space XY only: casters inside an inner
// cascade's core are culled from the outer maps, so an inner receiver must never
// fall through to them. Out-of-range depth clamps to the map's depth range.
bool InsideShadowCascadeXY(vec3 projected, float coverage)
{
    return max(abs(projected.x), abs(projected.y)) < coverage;
}
bool InsideShadowCascade(vec3 projected, float coverage)
{
    return InsideShadowCascadeXY(projected, coverage) && projected.z >= 0.0 && projected.z <= 1.0;
}
float ShadowCascadeBlend(vec3 projected, float coverage)
{
    float width = max(uShadowCascadeCoverage.w, 0.001);
    return smoothstep(max(coverage - width, 0.0), coverage, max(abs(projected.x), abs(projected.y)));
}
vec2 ShadowReceiverGradient(vec3 worldDx, vec3 worldDy, mat4 lightMatrix)
{
    // Differentiate local world position, then transform the differentials.
    // Differencing already translated/normalized shadow depth loses the slope
    // when its change per screen pixel is smaller than a float ULP near 0.5.
    vec3 dx = (lightMatrix * vec4(worldDx, 0.0)).xyz * vec3(0.5, kTargetUvScaleY, 1.0);
    vec3 dy = (lightMatrix * vec4(worldDy, 0.0)).xyz * vec3(0.5, kTargetUvScaleY, 1.0);
    // Normalize before testing the Jacobian. An absolute cutoff makes slope
    // compensation disappear as cascade scale or screen resolution changes.
    float derivativeScale = max(max(abs(dx.x), abs(dx.y)), max(abs(dy.x), abs(dy.y)));
    dx /= max(derivativeScale, 1e-20);
    dy /= max(derivativeScale, 1e-20);
    float determinant = dx.x * dy.y - dx.y * dy.x;
    if(abs(determinant) < 0.000001)
        return vec2(0.0);
    return vec2(dy.y * dx.z - dx.y * dy.z, dx.x * dy.z - dy.x * dx.z) / determinant;
}
// Percentage-closer soft shadows (Fernando 2005): the sun and the moon are
// discs (angular diameter tangent uShadowParameters.z, zero disables), so a
// shadow widens by the distance from caster to receiver times that tangent.
// Returns the penumbra's diameter in texels of the cascade lightMatrix for a
// receiver depthDifference (light depth) behind its blockers.
float PenumbraTexels(mat4 lightMatrix, float depthDifference, float texel)
{
    float depthPerUnit = length(vec3(lightMatrix[0][2], lightMatrix[1][2], lightMatrix[2][2]));
    float uvPerUnit = 0.5 * length(vec3(lightMatrix[0][0], lightMatrix[1][0], lightMatrix[2][0]));
    return depthDifference / max(depthPerUnit, 1e-20) * uShadowParameters.z * uvPerUnit / texel;
}
// Receiver-plane depths are exact on one plane. Across a concave crease of a
// faceted surface (classic terrain) the neighbouring texels lie above the
// extrapolated plane and would darken the edge with a thin line. Smoothed
// shading normals lean toward the neighbouring facets, so the lean from the
// geometric normal measures that crease: its slope is twice the lean's
// tangent (at most 2), and zero on a surface shaded with its own plane.
float ShadowCreaseSlope(vec3 worldDx, vec3 worldDy)
{
    vec3 geometric = cross(worldDx, worldDy);
    float geometricLength2 = dot(geometric, geometric), shadingLength2 = dot(vShadingNormal, vShadingNormal);
    if(geometricLength2 < 1e-30 || shadingLength2 < 1e-12)
        return 0.0;
    float cosine = abs(dot(geometric, vShadingNormal)) * inversesqrt(geometricLength2 * shadingLength2);
    float sine = sqrt(max(1.0 - cosine * cosine, 0.0));
    return min(2.0 * sine / max(cosine, 0.5), 2.0);
}
// A sample may lie above the extrapolated plane by the crease slope (light
// depth over light-space distance) times its distance; returns that depth
// per texel of the cascade lightMatrix.
float ShadowCreaseTolerance(mat4 lightMatrix, float texel, float creaseSlope)
{
    float depthPerUnit = length(vec3(lightMatrix[0][2], lightMatrix[1][2], lightMatrix[2][2]));
    float uvPerUnit = 0.5 * length(vec3(lightMatrix[0][0], lightMatrix[1][0], lightMatrix[2][0]));
    return creaseSlope * texel * depthPerUnit / max(uvPerUnit, 1e-20);
}

// A receiver in one cascade: its map position, reference depth, the depth
// slope of its plane per map UV (ShadowReceiverGradient) and the crease
// tolerance per texel of distance.
struct ShadowReceiver
{
    vec2 uv;
    float depth;
    vec2 gradient;
    float texel;
    float tolerance;
};
ShadowReceiver MakeShadowReceiver(vec3 projected, vec2 gradient, float cascadeTexel, mat4 lightMatrix,
    float creaseSlope)
{
    ShadowReceiver receiver;
    receiver.uv = NdcToTargetUv(projected.xy);
    receiver.texel = max(cascadeTexel, 0.0000001);
    receiver.depth = projected.z - max(uShadowParameters.y, 0.0);
    receiver.gradient = gradient;
    receiver.tolerance = ShadowCreaseTolerance(lightMatrix, receiver.texel, creaseSlope);
    return receiver;
}
// Gathers the 2x2 texels at grid cell + (x, y) and compares each with the
// receiver plane at its own centre: one reference for a bilinear quartet
// erases contacts on grazing receivers, a slope-sized bias detaches them.
// Gather order is lower-left, lower-right, upper-right, upper-left in texel rows;
// dx, dy are the texels' offsets from the receiver in texels. The crease
// tolerance grows with the texel's L1 distance, never below its Euclidean one.
vec4 ShadowGatherLit(sampler2D depths, ShadowReceiver receiver, vec2 base, vec2 fraction, int x, int y,
    out vec4 stored)
{
    vec4 dx = vec4(x, x + 1, x + 1, x) - fraction.x;
    vec4 dy = vec4(y + 1, y + 1, y, y) - fraction.y;
    stored = textureGather(depths, (base + vec2(x + 1, y + 1)) * receiver.texel);
    vec4 references = saturate(receiver.depth + receiver.texel * (dx * receiver.gradient.x + dy * receiver.gradient.y) -
        receiver.tolerance * (abs(dx) + abs(dy)));
    return vec4(lessThanEqual(references, stored));
}
// The continuous 3x3 tent over 4x4 texel centres: four gathers, sixteen
// comparisons, weights max(2 - |d|, 0) per axis.
float ShadowTent3(sampler2D depths, ShadowReceiver receiver)
{
    vec2 grid = receiver.uv / receiver.texel - 0.5;
    vec2 base = floor(grid), fraction = grid - base;
    float visibility = 0.0;
    vec4 stored;
    for(int y = -1; y <= 1; y += 2)
        for(int x = -1; x <= 1; x += 2)
        {
            vec4 dx = vec4(x, x + 1, x + 1, x) - fraction.x;
            vec4 dy = vec4(y + 1, y + 1, y, y) - fraction.y;
            visibility += dot(max(2.0 - abs(dx), 0.0) * max(2.0 - abs(dy), 0.0),
                ShadowGatherLit(depths, receiver, base, fraction, x, y, stored));
        }
    return visibility / 16.0;
}
// The continuous 5x5 tent over 6x6 texel centres: nine gathers, thirty-six
// comparisons, weights max(3 - |d|, 0) per axis. It also returns the mean
// depth of the blockers among those texels.
float ShadowTent5(sampler2D depths, ShadowReceiver receiver, out float blockerDepth, out float blockers)
{
    vec2 grid = receiver.uv / receiver.texel - 0.5;
    vec2 base = floor(grid), fraction = grid - base;
    float visibility = 0.0;
    blockerDepth = blockers = 0.0;
    vec4 stored;
    for(int y = -2; y <= 2; y += 2)
        for(int x = -2; x <= 2; x += 2)
        {
            vec4 dx = vec4(x, x + 1, x + 1, x) - fraction.x;
            vec4 dy = vec4(y + 1, y + 1, y, y) - fraction.y;
            vec4 lit = ShadowGatherLit(depths, receiver, base, fraction, x, y, stored);
            visibility += dot(max(3.0 - abs(dx), 0.0) * max(3.0 - abs(dy), 0.0), lit);
            blockerDepth += dot(1.0 - lit, stored);
            blockers += 4.0 - dot(lit, vec4(1.0));
        }
    blockerDepth /= max(blockers, 1.0);
    return visibility / 81.0;
}
// Contact-hardening penumbrae (Ultra): the blockers among the 5x5 tent's
// texels and four quads diagonally beyond it set the penumbra. Up to the tent's width the tent's exact result
// stays; a wider penumbra, far from any contact, is twelve bilinear
// comparisons in the sampler on a Vogel disk rotated per pixel and frame (the
// temporal resolve integrates them), each against the receiver plane less its
// rise across the compared quad.
float ShadowContactHardening(sampler2DShadow map, sampler2D depths, ShadowReceiver receiver, mat4 lightMatrix)
{
    float blockerDepth, blockers;
    float visibility = ShadowTent5(depths, receiver, blockerDepth, blockers);
    // Casters a little beyond the tent widen the penumbra outward as well.
    blockerDepth *= blockers;
    vec2 grid = receiver.uv / receiver.texel - 0.5;
    vec2 base = floor(grid), fraction = grid - base;
    for(int corner = 0; corner < 4; ++corner)
    {
        vec4 stored;
        vec4 lit = ShadowGatherLit(depths, receiver, base, fraction, (corner & 1) != 0 ? 4 : -5,
            (corner & 2) != 0 ? 4 : -5, stored);
        blockerDepth += dot(1.0 - lit, stored);
        blockers += 4.0 - dot(lit, vec4(1.0));
    }
    blockerDepth /= max(blockers, 1.0);
    float penumbra = blockers > 0.0 ?
        PenumbraTexels(lightMatrix, max(receiver.depth - blockerDepth, 0.0), receiver.texel) : 0.0;
    if(penumbra <= 5.0)
        return visibility;
    float radius = 0.5 * min(penumbra, 24.0) * receiver.texel;
    float bias = receiver.texel * (abs(receiver.gradient.x) + abs(receiver.gradient.y) + 1.4 * receiver.tolerance /
        max(receiver.texel, 1e-20));
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy + uShadowCascadeTexel.w * 5.588238,
        vec2(0.06711056, 0.00583715))));
    visibility = 0.0;
    for(int i = 0; i < 12; ++i)
    {
        float angle = 6.28318530718 * noise + 2.39996323 * float(i);
        vec2 uv = receiver.uv + radius * sqrt((float(i) + 0.5) / 12.0) * vec2(cos(angle), sin(angle));
        visibility += texture(map, vec3(uv, saturate(receiver.depth + dot(uv - receiver.uv, receiver.gradient) - bias)));
    }
    return visibility / 12.0;
}
// The near and middle filter of the quality setting: the 3x3 tent (Low and
// Medium, uRayTracing.y zero), the 5x5 tent (High) or contact hardening (Ultra,
// uShadowParameters.z the light's tangent). A program compiled for one filter
// (PRISTON_SHADOW_FILTER 0, 1 or 2) holds only that one.
float SampleShadowCascade(int cascade, ShadowReceiver receiver, mat4 lightMatrix)
{
#if !defined(PRISTON_SHADOW_FILTER)
    int shadowFilter = uRayTracing.y < 0.5 ? 0 : uShadowParameters.z > 0.0 ? 2 : 1;
#else
    const int shadowFilter = PRISTON_SHADOW_FILTER;
#endif
    if(shadowFilter == 0)
        return cascade == 0 ? ShadowTent3(uShadowDepth[0], receiver) : ShadowTent3(uShadowDepth[1], receiver);
    if(shadowFilter == 2)
        return cascade == 0 ? ShadowContactHardening(uShadowMap[0], uShadowDepth[0], receiver, lightMatrix) :
            ShadowContactHardening(uShadowMap[1], uShadowDepth[1], receiver, lightMatrix);
    float blockerDepth, blockers;
    return cascade == 0 ? ShadowTent5(uShadowDepth[0], receiver, blockerDepth, blockers) :
        ShadowTent5(uShadowDepth[1], receiver, blockerDepth, blockers);
}
vec3 SurfaceShadingNormal(vec3 worldDx, vec3 worldDy, vec3 shadingNormal)
{
    // Face the geometric normal toward the camera; worldDy points down the screen.
    vec3 normal = cross(worldDx, worldDy);
    if(dot(shadingNormal, shadingNormal) > 1e-12)
        normal = dot(shadingNormal, normal) < 0.0 ? -shadingNormal : shadingNormal;
    return normal * inversesqrt(max(dot(normal, normal), 1e-30));
}
float ShadowReceiverFacing(vec3 worldDx, vec3 worldDy, mat4 lightMatrix)
{
    vec3 normal = SurfaceShadingNormal(worldDx, worldDy, vShadingNormal);
    vec3 toLight = uEnvironmentAmbient.w > 0.5 ? uEnvironmentToSun.xyz :
        -vec3(lightMatrix[0][2], lightMatrix[1][2], lightMatrix[2][2]);
    float normalLength2 = dot(normal, normal);
    float lightLength2 = dot(toLight, toLight);
    if(normalLength2 < 1e-30 || lightLength2 < 1e-30)
        return 1.0;
    float cosine = dot(normal, toLight) * inversesqrt(normalLength2) * inversesqrt(lightLength2);
    // Authored smooth normals control incidence; geometric derivatives remain
    // exclusively responsible for receiver-plane depth correction.
    return saturate(cosine);
}
#ifdef PRISTON_RAY_QUERY
// The receiver leaves its surface by about two pixel footprints along the
// geometric normal (toward the sun) before the shadow ray starts.
float RaySunVisibility(vec3 worldDx, vec3 worldDy, mat4 lightMatrix)
{
    vec3 toSun = normalize(-vec3(lightMatrix[0][2], lightMatrix[1][2], lightMatrix[2][2]));
    vec3 normal = cross(worldDx, worldDy);
    normal *= inversesqrt(max(dot(normal, normal), 1e-30));
    if(dot(normal, toSun) < 0.0)
        normal = -normal;
    float footprint = max(length(worldDx), length(worldDy));
    vec3 origin = vShadowReceiverPosition + normal * (2.0 * footprint + 0.01) + toSun * footprint;
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy + uShadowCascadeTexel.w * 5.588238,
        vec2(0.06711056, 0.00583715))));
    float noise2 = fract(noise * 1.61803398875 + 0.5 * uShadowCascadeTexel.w / 8.0);
    return TraceSunVisibility(origin, toSun, uShadowParameters.z, vec2(noise, noise2), uRayTracing.x);
}
#endif
float DirectionalShadowTerm(bool rejectFragment, bool applyIncidence, out float uncoveredValue)
{
    uncoveredValue = 1.0;
    bool hasShadows = uShadowParameters.w >= 0.5 && uShadowParameters.x > 0.0;
    if(!hasShadows && uEnvironmentAmbient.w <= 0.5)
        return 1.0;
    // Derivatives must be evaluated before divergent cascade branches.
    vec3 worldDx = dFdx(vShadowReceiverPosition);
    vec3 worldDy = ScreenDdy(vShadowReceiverPosition);
    // Derivatives are ready; rejected cutouts need no comparison fetches.
    if(rejectFragment) discard;
    float facing = applyIncidence ? ShadowReceiverFacing(worldDx, worldDy, uLightViewProjection[0]) : 1.0;
    float creaseSlope = ShadowCreaseSlope(worldDx, worldDy);
    uncoveredValue = uEnvironmentAmbient.w > 0.5 ? facing : 1.0;
    if(!hasShadows) return facing;
    vec4 nearPosition = CascadePosition(0), middlePosition = CascadePosition(1), farPosition = CascadePosition(2);
    vec3 nearPoint = nearPosition.xyz / nearPosition.w;
    vec3 middlePoint = middlePosition.xyz / middlePosition.w;
    vec3 farPoint = farPosition.xyz / farPosition.w;
    float uncovered = uEnvironmentAmbient.w > 0.5 ? facing : 1.0;
    float nearCoverage = uShadowCascadeCoverage.x;
    float middleCoverage = uShadowCascadeCoverage.y;
    float farCoverage = uShadowCascadeCoverage.z;
#ifdef PRISTON_RAY_QUERY
    // The cascades' coverage and far fade, with visibility from a ray.
    if(!InsideShadowCascade(farPoint, farCoverage))
        return uncovered;
    float fade = InsideShadowCascadeXY(middlePoint, middleCoverage) ? 0.0 : ShadowCascadeBlend(farPoint, farCoverage);
    if(facing <= 0.0)
        return uncovered * fade;
    return mix(RaySunVisibility(worldDx, worldDy, uLightViewProjection[0]) * facing, uncovered, fade);
#endif
    // A receiver in a transition band takes the outer cascade with the band's
    // share: dithered per pixel and frame when the temporal resolve integrates
    // it (one cascade sampled), crossfaded otherwise.
    bool dithered = any(notEqual(uOutputParameters.zw, vec2(0.0)));
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy + uShadowCascadeTexel.w * 5.588238,
        vec2(0.06711056, 0.00583715))));
    if(InsideShadowCascadeXY(nearPoint, nearCoverage) || InsideShadowCascadeXY(middlePoint, middleCoverage))
    {
        // Incidence already makes this receiver fully unlit. Skip all PCF
        // fetches, but only inside coverage (the far edge still fades to lit).
        if(facing <= 0.0)
            return 0.0;
        bool near = InsideShadowCascadeXY(nearPoint, nearCoverage);
        int inner = near ? 0 : 1;
        vec3 innerPoint = near ? nearPoint : middlePoint;
        vec3 outerPoint = near ? middlePoint : farPoint;
        float blend = ShadowCascadeBlend(innerPoint, near ? nearCoverage : middleCoverage);
        bool outerValid = InsideShadowCascade(outerPoint, near ? middleCoverage : farCoverage);
        if(dithered && outerValid && noise < blend)
        {
            ShadowReceiver outer = MakeShadowReceiver(outerPoint,
                ShadowReceiverGradient(worldDx, worldDy, uLightViewProjection[inner + 1]),
                inner == 0 ? uShadowCascadeTexel.y : uShadowCascadeTexel.z, uLightViewProjection[inner + 1], creaseSlope);
            return (inner == 0 ? SampleShadowCascade(1, outer, uLightViewProjection[1]) :
                ShadowTent3(uShadowDepth[2], outer)) * facing;
        }
        ShadowReceiver receiver = MakeShadowReceiver(innerPoint,
            ShadowReceiverGradient(worldDx, worldDy, uLightViewProjection[inner]),
            inner == 0 ? uShadowCascadeTexel.x : uShadowCascadeTexel.y, uLightViewProjection[inner], creaseSlope);
        float visibility = SampleShadowCascade(inner, receiver, uLightViewProjection[inner]);
        if(!dithered && blend > 0.0 && outerValid)
        {
            ShadowReceiver outer = MakeShadowReceiver(outerPoint,
                ShadowReceiverGradient(worldDx, worldDy, uLightViewProjection[inner + 1]),
                inner == 0 ? uShadowCascadeTexel.y : uShadowCascadeTexel.z, uLightViewProjection[inner + 1], creaseSlope);
            visibility = mix(visibility, inner == 0 ? SampleShadowCascade(1, outer, uLightViewProjection[1]) :
                ShadowTent3(uShadowDepth[2], outer), blend);
        }
        return visibility * facing;
    }
    if(InsideShadowCascade(farPoint, farCoverage))
    {
        float fade = ShadowCascadeBlend(farPoint, farCoverage);
        if(facing <= 0.0)
            return uncovered * fade;
        ShadowReceiver receiver = MakeShadowReceiver(farPoint,
            ShadowReceiverGradient(worldDx, worldDy, uLightViewProjection[2]), uShadowCascadeTexel.z,
            uLightViewProjection[2], creaseSlope);
        return mix(ShadowTent3(uShadowDepth[2], receiver) * facing, uncovered, fade);
    }
    return uncovered;
}
// Environment receivers fade occlusion by the opacity in uShadowParameters.x;
// legacy receivers apply it as strength at their call site.
float EvaluateDirectionalShadowCore(bool rejectFragment, bool applyIncidence)
{
    float uncovered;
    float shadow = DirectionalShadowTerm(rejectFragment, applyIncidence, uncovered) * gSceneOcclusion.y;
    float opacity = saturate(uShadowParameters.x);
    return (uEnvironmentAmbient.w > 0.5 && opacity < 1.0 ? mix(uncovered, shadow, opacity) : shadow) * CloudShadow();
}

float EvaluateDirectionalShadow(bool rejectFragment)
{
    return EvaluateDirectionalShadowCore(rejectFragment, true);
}
