// Directional shadow receivers. Binding 27 holds the near, middle and far
// cascade depth maps unfiltered, gathered four texels at a time; binding 8 the
// same maps with a comparison sampler (four comparisons filtered bilinearly),
// for wide penumbrae.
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
// Orthographic cascades: map UV per world unit across the light and light depth
// per world unit along it.
float CascadeUvPerUnit(mat4 lightMatrix)
{
    return 0.5 * length(vec3(lightMatrix[0][0], lightMatrix[1][0], lightMatrix[2][0]));
}
float CascadeDepthPerUnit(mat4 lightMatrix)
{
    return length(vec3(lightMatrix[0][2], lightMatrix[1][2], lightMatrix[2][2]));
}
// Percentage-closer soft shadows (Fernando 2005): the sun and the moon are
// discs (angular diameter tangent uShadowParameters.z, zero disables), so a
// shadow widens by the distance from caster to receiver times that tangent.
// Returns the penumbra's diameter in texels of the cascade lightMatrix for a
// receiver depthDifference (light depth) behind its blockers.
float PenumbraTexels(mat4 lightMatrix, float depthDifference, float texel)
{
    return depthDifference / max(CascadeDepthPerUnit(lightMatrix), 1e-20) * uShadowParameters.z *
        CascadeUvPerUnit(lightMatrix) / texel;
}

// A receiver in one cascade: its map position and the depth compared with the
// stored ones. Normal offset (Holbein 2011): the point moves along its normal by
// 0.8 to 2.4 texels of the cascade and its depth toward the light by 0.5 to 2
// texels as the surface turns from the light, so grazing faceted ground keeps
// no acne while a contact on a surface facing the light stays attached.
struct ShadowReceiver
{
    vec2 uv;
    float reference;
    float texel;
};
ShadowReceiver MakeShadowReceiver(int cascade, vec3 position, vec3 offsetNormal, float incidence)
{
    mat4 lightMatrix = uLightViewProjection[cascade];
    ShadowReceiver receiver;
    receiver.texel = max(uShadowCascadeTexel[cascade], 0.0000001);
    float texelWorld = receiver.texel / max(CascadeUvPerUnit(lightMatrix), 1e-20);
    float slope = 1.0 - incidence;
    vec4 projected = lightMatrix * vec4(position + offsetNormal * (texelWorld * (0.8 + 1.6 * slope)), 1.0);
    receiver.uv = NdcToTargetUv(projected.xy / projected.w);
    receiver.reference = saturate(projected.z / projected.w) - max(uShadowParameters.y, 0.0) -
        texelWorld * (0.5 + 1.5 * slope) * CascadeDepthPerUnit(lightMatrix);
    return receiver;
}
// The continuous tent of half-width reach texels around the receiver: reach 2
// is the 3x3 tent (four gathers over 4x4 texels), reach 3 the 5x5 tent (nine
// gathers over 6x6). Each texel weighs (reach - |dx|)(reach - |dy|) by its
// distance to the receiver, so an edge slides continuously and the result is
// the same in every frame. Gather order is lower-left, lower-right,
// upper-right, upper-left in texel rows. Also sums the depth and count of the
// blocking texels.
float ShadowTent(sampler2D depths, ShadowReceiver receiver, const int reach, out float blockerDepth,
    out float blockers)
{
    vec2 grid = receiver.uv / receiver.texel - 0.5;
    vec2 base = floor(grid), fraction = grid - base;
    float lit = 0.0;
    blockerDepth = blockers = 0.0;
    for(int y = 1 - reach; y < reach; y += 2)
        for(int x = 1 - reach; x < reach; x += 2)
        {
            vec4 dx = vec4(x, x + 1, x + 1, x) - fraction.x;
            vec4 dy = vec4(y + 1, y + 1, y, y) - fraction.y;
            vec4 stored = textureGather(depths, (base + vec2(x + 1, y + 1)) * receiver.texel);
            vec4 lit4 = vec4(greaterThanEqual(stored, vec4(receiver.reference)));
            lit += dot(max(float(reach) - abs(dx), 0.0) * max(float(reach) - abs(dy), 0.0), lit4);
            blockerDepth += dot(1.0 - lit4, stored);
            blockers += 4.0 - dot(lit4, vec4(1.0));
        }
    return lit / float(reach * reach * reach * reach);
}
float ShadowTent(sampler2D depths, ShadowReceiver receiver, const int reach)
{
    float blockerDepth, blockers;
    return ShadowTent(depths, receiver, reach, blockerDepth, blockers);
}
const vec2 kShadowDisk[16] = vec2[](
    vec2(-0.942016, -0.399062), vec2(0.945586, -0.768907), vec2(-0.094184, -0.929388), vec2(0.344959, 0.293877),
    vec2(-0.915885, 0.457714), vec2(-0.815442, -0.879124), vec2(-0.382775, 0.276768), vec2(0.974844, 0.756484),
    vec2(0.443233, -0.975115), vec2(0.537430, -0.473734), vec2(-0.264969, -0.418930), vec2(0.791975, 0.190902),
    vec2(-0.241888, 0.997065), vec2(-0.814100, 0.914376), vec2(0.199841, 0.786414), vec2(0.143832, -0.141008));
// Contact-hardening penumbrae (Ultra): the 3x3 tent keeps a contact as sharp as
// it is; the blockers among its texels and two rings of corners three and five
// texels out set the penumbra. A penumbra radius over 1.5 texels (a tall caster
// far above the receiver) blends by three texels into a 16-tap disk of that
// radius (at most nine texels) of bilinear comparisons in the sampler, turned
// per pixel, and per frame while the temporal resolve integrates it.
float ShadowContactHardening(sampler2DShadow map, sampler2D depths, ShadowReceiver receiver, mat4 lightMatrix,
    float noise)
{
    float blockerDepth, blockers;
    float lit = ShadowTent(depths, receiver, 2, blockerDepth, blockers);
    vec2 base = floor(receiver.uv / receiver.texel - 0.5);
    for(int corner = 0; corner < 8; ++corner)
    {
        float far = corner < 4 ? 3.0 : 5.0;
        vec2 offset = vec2((corner & 1) != 0 ? far : -far - 1.0, (corner & 2) != 0 ? far : -far - 1.0);
        vec4 stored = textureGather(depths, (base + offset + 1.0) * receiver.texel);
        vec4 blocking = vec4(lessThan(stored, vec4(receiver.reference)));
        blockerDepth += dot(blocking, stored);
        blockers += dot(blocking, vec4(1.0));
    }
    float radius = blockers > 0.0 ? 0.5 * PenumbraTexels(lightMatrix,
        max(receiver.reference - blockerDepth / blockers, 0.0), receiver.texel) : 0.0;
    float disk = saturate((radius - 1.5) / 1.5);
    if(disk <= 0.0)
        return lit;
    float angle = 6.28318530718 * noise;
    mat2 rotation = mat2(cos(angle), sin(angle), -sin(angle), cos(angle)) * (min(radius, 9.0) * receiver.texel);
    float diskLit = 0.0;
    for(int i = 0; i < 16; ++i)
        diskLit += texture(map, vec3(receiver.uv + rotation * kShadowDisk[i], receiver.reference));
    return mix(lit, diskLit / 16.0, disk);
}
// The near and middle filter of the quality setting: the 3x3 tent (Low and
// Medium, uRayTracing.y zero), the 5x5 tent (High) or contact hardening (Ultra,
// uShadowParameters.z the light's tangent). A program compiled for one filter
// (PRISTON_SHADOW_FILTER 0, 1 or 2) holds only that one. The far cascade takes
// the 3x3 tent.
float SampleShadowCascade(int cascade, ShadowReceiver receiver, float noise)
{
    if(cascade == 2)
        return ShadowTent(uShadowDepth[2], receiver, 2);
#if !defined(PRISTON_SHADOW_FILTER)
    int shadowFilter = uRayTracing.y < 0.5 ? 0 : uShadowParameters.z > 0.0 ? 2 : 1;
#else
    const int shadowFilter = PRISTON_SHADOW_FILTER;
#endif
    if(shadowFilter == 0)
        return cascade == 0 ? ShadowTent(uShadowDepth[0], receiver, 2) : ShadowTent(uShadowDepth[1], receiver, 2);
    if(shadowFilter == 2)
        return cascade == 0 ?
            ShadowContactHardening(uShadowMap[0], uShadowDepth[0], receiver, uLightViewProjection[0], noise) :
            ShadowContactHardening(uShadowMap[1], uShadowDepth[1], receiver, uLightViewProjection[1], noise);
    return cascade == 0 ? ShadowTent(uShadowDepth[0], receiver, 3) : ShadowTent(uShadowDepth[1], receiver, 3);
}
vec3 SurfaceShadingNormal(vec3 worldDx, vec3 worldDy, vec3 shadingNormal)
{
    // Face the geometric normal toward the camera; worldDy points down the screen.
    vec3 normal = cross(worldDx, worldDy);
    if(dot(shadingNormal, shadingNormal) > 1e-12)
        normal = dot(shadingNormal, normal) < 0.0 ? -shadingNormal : shadingNormal;
    return normal * inversesqrt(max(dot(normal, normal), 1e-30));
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
// Light-space position of a receiver in a cascade (orthographic).
vec3 CascadePoint(int cascade, vec3 position)
{
    return (uLightViewProjection[cascade] * vec4(position, 1.0)).xyz;
}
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
    // Authored smooth normals control incidence and the normal offset.
    vec3 normal = SurfaceShadingNormal(worldDx, worldDy, vShadingNormal);
    vec3 toLight = uEnvironmentAmbient.w > 0.5 ? uEnvironmentToSun.xyz :
        -vec3(uLightViewProjection[0][0][2], uLightViewProjection[0][1][2], uLightViewProjection[0][2][2]);
    float lightLength2 = dot(toLight, toLight);
    float cosine = lightLength2 < 1e-30 || dot(normal, normal) < 1e-30 ? 1.0 :
        dot(normal, toLight) * inversesqrt(lightLength2);
    float facing = applyIncidence ? saturate(cosine) : 1.0;
    uncoveredValue = uEnvironmentAmbient.w > 0.5 ? facing : 1.0;
    if(!hasShadows) return facing;
    float uncovered = uncoveredValue;
    vec3 position = vShadowReceiverPosition + ReceiverOrigin();
    vec3 nearPoint = CascadePoint(0, position), middlePoint = CascadePoint(1, position);
    float nearCoverage = uShadowCascadeCoverage.x;
    float middleCoverage = uShadowCascadeCoverage.y;
    float farCoverage = uShadowCascadeCoverage.z;
#ifdef PRISTON_RAY_QUERY
    // The cascades' coverage and far fade, with visibility from a ray.
    vec3 rayFarPoint = CascadePoint(2, position);
    if(!InsideShadowCascade(rayFarPoint, farCoverage))
        return uncovered;
    float rayFade = InsideShadowCascadeXY(middlePoint, middleCoverage) ? 0.0 :
        ShadowCascadeBlend(rayFarPoint, farCoverage);
    if(facing <= 0.0)
        return uncovered * rayFade;
    return mix(RaySunVisibility(worldDx, worldDy, uLightViewProjection[0]) * facing, uncovered, rayFade);
#endif
    // A sheet takes the offset toward the light on whichever face it shows.
    vec3 offsetNormal = cosine < 0.0 ? -normal : normal;
    float incidence = abs(cosine);
    // A receiver in a transition band takes the outer cascade with the band's
    // share: dithered per pixel and frame when the temporal resolve integrates
    // it (one cascade sampled), crossfaded otherwise.
    bool dithered = any(notEqual(uOutputParameters.zw, vec2(0.0)));
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy + (dithered ? uShadowCascadeTexel.w : 0.0) * 5.588238,
        vec2(0.06711056, 0.00583715))));
    bool near = InsideShadowCascadeXY(nearPoint, nearCoverage);
    if(near || InsideShadowCascadeXY(middlePoint, middleCoverage))
    {
        // Incidence already makes this receiver fully unlit. Skip all PCF
        // fetches, but only inside coverage (the far edge still fades to lit).
        if(facing <= 0.0)
            return 0.0;
        int inner = near ? 0 : 1;
        vec3 outerPoint = near ? middlePoint : CascadePoint(2, position);
        float blend = ShadowCascadeBlend(near ? nearPoint : middlePoint, near ? nearCoverage : middleCoverage);
        bool outerValid = InsideShadowCascade(outerPoint, near ? middleCoverage : farCoverage);
        if(dithered && outerValid && noise < blend)
            return SampleShadowCascade(inner + 1, MakeShadowReceiver(inner + 1, position, offsetNormal, incidence),
                noise) * facing;
        float visibility = SampleShadowCascade(inner, MakeShadowReceiver(inner, position, offsetNormal, incidence),
            noise);
        if(!dithered && blend > 0.0 && outerValid)
            visibility = mix(visibility, SampleShadowCascade(inner + 1,
                MakeShadowReceiver(inner + 1, position, offsetNormal, incidence), noise), blend);
        return visibility * facing;
    }
    vec3 farPoint = CascadePoint(2, position);
    if(InsideShadowCascade(farPoint, farCoverage))
    {
        float fade = ShadowCascadeBlend(farPoint, farCoverage);
        if(facing <= 0.0)
            return uncovered * fade;
        return mix(SampleShadowCascade(2, MakeShadowReceiver(2, position, offsetNormal, incidence), noise) * facing,
            uncovered, fade);
    }
    return uncovered;
}
// Environment receivers fade occlusion by the opacity in uShadowParameters.x;
// legacy receivers apply it as strength at their call site.
float EvaluateDirectionalShadowCore(bool rejectFragment, bool applyIncidence)
{
    float uncovered;
    float shadow = DirectionalShadowTerm(rejectFragment, applyIncidence, uncovered);
    if(rejectFragment) discard;
    ResolveSceneOcclusion();
    shadow *= gSceneOcclusion.y;
    float opacity = saturate(uShadowParameters.x);
    return (uEnvironmentAmbient.w > 0.5 && opacity < 1.0 ? mix(uncovered, shadow, opacity) : shadow) * CloudShadow();
}

float EvaluateDirectionalShadow(bool rejectFragment)
{
    return EvaluateDirectionalShadowCore(rejectFragment, true);
}
