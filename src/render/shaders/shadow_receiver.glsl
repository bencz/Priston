// Directional shadow receivers. Bindings 8-10 hold the near, middle and far
// cascade depth maps, sampled point/clamp without comparison.
layout(binding = 8) uniform sampler2D uShadowMap[3];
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
// Gather order is lower-left, lower-right, upper-right, upper-left in texel rows.
vec4 ShadowDepthQuad(sampler2D depthMap, vec2 corner, float texel)
{
    return textureGather(depthMap, corner);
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
// A wide penumbra: bilinear comparisons at twelve points of a Vogel disk of
// radius texels, each at its own receiver-plane depth, rotated per pixel and
// frame (uShadowCascadeTexel.w); temporal antialiasing integrates the noise.
float SampleSoftShadow(sampler2D depthMap, vec2 uv, float referenceDepth, vec2 gradient, float texel, float radius,
    float tolerance)
{
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy + uShadowCascadeTexel.w * 5.588238,
        vec2(0.06711056, 0.00583715))));
    float visibility = 0.0;
    for(int i = 0; i < 12; ++i)
    {
        float angle = 6.28318530718 * noise + 2.39996323 * float(i);
        vec2 offset = radius * sqrt((float(i) + 0.5) / 12.0) * vec2(cos(angle), sin(angle));
        vec2 grid = uv / texel - 0.5 + offset;
        vec2 fraction = grid - floor(grid);
        vec4 depths = ShadowDepthQuad(depthMap, (floor(grid) + 1.0) * texel, texel);
        vec4 dx = offset.x + vec4(0.0, 1.0, 1.0, 0.0) - fraction.x;
        vec4 dy = offset.y + vec4(1.0, 1.0, 0.0, 0.0) - fraction.y;
        vec4 lit = vec4(lessThanEqual(saturate(referenceDepth + texel * (dx * gradient.x + dy * gradient.y) -
            tolerance * sqrt(dx * dx + dy * dy)), depths));
        visibility += mix(mix(lit.w, lit.z, fraction.x), mix(lit.x, lit.y, fraction.x), fraction.y);
    }
    return visibility / 12.0;
}
float SampleShadowCascadeCompact(sampler2D depthMap, vec3 projected, vec2 gradient, float cascadeTexel,
    mat4 lightMatrix, float creaseSlope);
// The 5x5 tent (High and Ultra; the 3x3 tent otherwise), widened into
// contact-hardening penumbrae when the light has an angular size (Ultra).
float SampleShadowCascade(sampler2D depthMap, vec3 projected, vec2 gradient, float cascadeTexel, mat4 lightMatrix,
    float creaseSlope)
{
    if(uRayTracing.y < 0.5)
        return SampleShadowCascadeCompact(depthMap, projected, gradient, cascadeTexel, lightMatrix, creaseSlope);
    float texel = max(cascadeTexel, 0.0000001);
    vec2 grid = NdcToTargetUv(projected.xy) / texel - 0.5;
    vec2 fraction = grid - floor(grid);
    vec2 base = floor(grid);
    float referenceDepth = projected.z - max(uShadowParameters.y, 0.0);
    float tolerance = ShadowCreaseTolerance(lightMatrix, texel, creaseSlope);
    float visibility = 0.0;
    float blockerDepth = 0.0, blockers = 0.0;
    // The continuous 5x5 tent spans 6x6 texel centers between grid positions.
    // Nine gathers retain all 36 comparisons. Each texel needs its own plane
    // depth: one reference for a bilinear quartet erases grazing contacts and
    // introduces bands as the light moves. No slope-sized receiver bias.
    for(int y = -2; y <= 2; y += 2)
    {
        for(int x = -2; x <= 2; x += 2)
        {
            vec4 dx = vec4(x, x + 1, x + 1, x) - fraction.x;
            vec4 dy = vec4(y + 1, y + 1, y, y) - fraction.y;
            vec4 weights = max(3.0 - abs(dx), 0.0) * max(3.0 - abs(dy), 0.0);
            vec4 depths = ShadowDepthQuad(depthMap, (base + vec2(x + 1, y + 1)) * texel, texel);
            vec4 references = saturate(referenceDepth + texel * (dx * gradient.x + dy * gradient.y) -
                tolerance * sqrt(dx * dx + dy * dy));
            vec4 lit = vec4(lessThanEqual(references, depths));
            visibility += dot(weights, lit);
            blockerDepth += dot(1.0 - lit, depths);
            blockers += 4.0 - dot(lit, vec4(1.0));
        }
    }
    visibility /= 81.0;
    if(uShadowParameters.z <= 0.0)
        return visibility;
    // Casters a little beyond the tent widen the penumbra outward as well.
    for(int corner = 0; corner < 4; ++corner)
    {
        int x = (corner & 1) != 0 ? 4 : -5, y = (corner & 2) != 0 ? 4 : -5;
        vec4 dx = vec4(x, x + 1, x + 1, x) - fraction.x;
        vec4 dy = vec4(y + 1, y + 1, y, y) - fraction.y;
        vec4 depths = ShadowDepthQuad(depthMap, (base + vec2(x + 1, y + 1)) * texel, texel);
        vec4 lit = vec4(lessThanEqual(saturate(referenceDepth + texel * (dx * gradient.x + dy * gradient.y) -
            tolerance * sqrt(dx * dx + dy * dy)), depths));
        blockerDepth += dot(1.0 - lit, depths);
        blockers += 4.0 - dot(lit, vec4(1.0));
    }
    // Penumbrae up to the tent's width keep the tent's exact result.
    float penumbra = blockers > 0.0 ?
        PenumbraTexels(lightMatrix, max(referenceDepth - blockerDepth / max(blockers, 1.0), 0.0), texel) : 0.0;
    if(penumbra > 5.0)
        visibility = SampleSoftShadow(depthMap, NdcToTargetUv(projected.xy), referenceDepth, gradient, texel,
            0.5 * min(penumbra, 24.0), tolerance);
    return visibility;
}
// The far cascade's continuous 3x3 tent spans 4x4 texel centers: four gathers
// and sixteen comparisons, each at its own receiver-plane depth. At the far map's
// half density its penumbra stays close to the 5x5 tent of a full-density map.
float SampleShadowCascadeCompact(sampler2D depthMap, vec3 projected, vec2 gradient, float cascadeTexel,
    mat4 lightMatrix, float creaseSlope)
{
    float texel = max(cascadeTexel, 0.0000001);
    vec2 grid = NdcToTargetUv(projected.xy) / texel - 0.5;
    vec2 fraction = grid - floor(grid);
    vec2 base = floor(grid);
    float referenceDepth = projected.z - max(uShadowParameters.y, 0.0);
    float tolerance = ShadowCreaseTolerance(lightMatrix, texel, creaseSlope);
    float visibility = 0.0;
    for(int y = -1; y <= 1; y += 2)
    {
        for(int x = -1; x <= 1; x += 2)
        {
            vec4 dx = vec4(x, x + 1, x + 1, x) - fraction.x;
            vec4 dy = vec4(y + 1, y + 1, y, y) - fraction.y;
            vec4 weights = max(2.0 - abs(dx), 0.0) * max(2.0 - abs(dy), 0.0);
            vec4 depths = ShadowDepthQuad(depthMap, (base + vec2(x + 1, y + 1)) * texel, texel);
            vec4 references = saturate(referenceDepth + texel * (dx * gradient.x + dy * gradient.y) -
                tolerance * sqrt(dx * dx + dy * dy));
            visibility += dot(weights, vec4(lessThanEqual(references, depths)));
        }
    }
    return visibility / 16.0;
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
    if(InsideShadowCascadeXY(nearPoint, nearCoverage))
    {
        // Incidence already makes this receiver fully unlit. Skip all PCF
        // fetches, but only inside coverage (the far edge still fades to lit).
        if(facing <= 0.0)
            return 0.0;
        float visibility = SampleShadowCascade(uShadowMap[0], nearPoint,
            ShadowReceiverGradient(worldDx, worldDy, uLightViewProjection[0]), uShadowCascadeTexel.x,
            uLightViewProjection[0], creaseSlope);
        float blend = ShadowCascadeBlend(nearPoint, nearCoverage);
        if(blend > 0.0 && InsideShadowCascade(middlePoint, middleCoverage))
            visibility = mix(visibility, SampleShadowCascade(uShadowMap[1], middlePoint,
                ShadowReceiverGradient(worldDx, worldDy, uLightViewProjection[1]), uShadowCascadeTexel.y,
                uLightViewProjection[1], creaseSlope), blend);
        return visibility * facing;
    }
    if(InsideShadowCascadeXY(middlePoint, middleCoverage))
    {
        if(facing <= 0.0)
            return 0.0;
        float visibility = SampleShadowCascade(uShadowMap[1], middlePoint,
            ShadowReceiverGradient(worldDx, worldDy, uLightViewProjection[1]), uShadowCascadeTexel.y,
            uLightViewProjection[1], creaseSlope);
        float blend = ShadowCascadeBlend(middlePoint, middleCoverage);
        if(blend > 0.0 && InsideShadowCascade(farPoint, farCoverage))
            visibility = mix(visibility, SampleShadowCascadeCompact(uShadowMap[2], farPoint,
                ShadowReceiverGradient(worldDx, worldDy, uLightViewProjection[2]), uShadowCascadeTexel.z,
                uLightViewProjection[2], creaseSlope), blend);
        return visibility * facing;
    }
    if(InsideShadowCascade(farPoint, farCoverage))
    {
        if(facing <= 0.0)
            return uncovered * ShadowCascadeBlend(farPoint, farCoverage);
        return mix(SampleShadowCascadeCompact(uShadowMap[2], farPoint,
            ShadowReceiverGradient(worldDx, worldDy, uLightViewProjection[2]), uShadowCascadeTexel.z,
            uLightViewProjection[2], creaseSlope) * facing, uncovered,
            ShadowCascadeBlend(farPoint, farCoverage));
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
