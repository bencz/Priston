#version 460
#extension GL_GOOGLE_include_directive : require
#ifdef PRISTON_RAY_QUERY
#extension GL_EXT_ray_query : require
#extension GL_EXT_nonuniform_qualifier : require
#endif
#include "common.glsl"
#include "ambient_occlusion_interface.glsl"
#ifdef PRISTON_RAY_QUERY
#include "ray_scene.glsl"
#endif

// Ground-truth ambient occlusion (Jimenez et al. 2016, after XeGTAO) and
// screen-space contact shadows, evaluated at half resolution from the camera
// depth of the opaque scene (Direct3D clip depth, one sample per pixel), and
// the indirect light of the surfaces that occlude (horizon-based indirect
// lighting, Mayaux 2018): each sample that raises a slice's horizon covers
// the arc between the old and the new horizon with its radiance in the
// previous resolved scene. Only PRISTON_AO_INDIRECT programs gather that light
// (frames with physically based receivers and the IndirectLight setting).
layout(binding = 0) uniform sampler2D uDepth;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 fragmentColor;
#ifdef PRISTON_AO_INDIRECT
layout(binding = 1) uniform sampler2D uPreviousScene;
// rgb indirect light (cosine-weighted mean radiance of the occluded arcs).
layout(location = 1) out vec4 indirectColor;
#endif

const float kPi = 3.14159265359;
const int kSliceCount = 2;
const int kStepsPerSide = 6;
const int kContactSteps = 8;

vec2 TargetUvToNdc(vec2 uv)
{
    return (uv - 0.5) / vec2(0.5, kTargetUvScaleY);
}
float DepthAt(ivec2 texel)
{
    return texelFetch(uDepth, clamp(texel, ivec2(0), ivec2(uDepthSize.xy) - 1), 0).r;
}
vec3 Reconstruct(vec2 uv, float depth)
{
    vec2 ndc = TargetUvToNdc(uv);
    return (uReconstruction[0].xyz + ndc.x * uReconstruction[1].xyz + ndc.y * uReconstruction[2].xyz +
        depth * uReconstruction[3].xyz) / (depth * uReconstruction[0].w + uReconstruction[1].w);
}
vec3 PositionAt(ivec2 texel)
{
    return Reconstruct((vec2(texel) + 0.5) * uDepthSize.zw, DepthAt(texel));
}
vec3 ProjectUv(vec3 position)
{
    vec4 clip = uViewProjection * vec4(position, 1.0);
    return vec3(NdcToTargetUv(clip.xy / clip.w), clip.w);
}
// Slice directions on the texel lattice, a quarter turn in eighths: samples at
// whole multiples land on texel centres of the slice line, so rounding never
// moves them off it and a plane does not occlude itself.
const ivec2 kSliceDirections[8] = ivec2[8](ivec2(1, 0), ivec2(5, 1), ivec2(5, 2), ivec2(3, 2),
    ivec2(1, 1), ivec2(2, 3), ivec2(2, 5), ivec2(1, 5));
// Ordered 4x4 rank: the filter's 4x4 box averages every rotation and offset.
float Rank(ivec2 pixel)
{
    const float kRank[16] = float[16](0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0,
        3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
    return (kRank[(pixel.y & 3) * 4 + (pixel.x & 3)] + 0.5) / 16.0;
}
float FastAcos(float x)
{
    float a = abs(x);
    float result = (-0.156583 * a + kPi * 0.5) * sqrt(max(1.0 - a, 0.0));
    return x >= 0.0 ? result : kPi - result;
}

#ifdef PRISTON_AO_INDIRECT
// The previous resolved scene's light at a camera-relative position, or none
// off its image or without one.
vec3 PreviousRadiance(vec3 position)
{
    if(uIndirectParameters.x < 0.5)
        return vec3(0.0);
    vec4 clip = uPreviousViewProjection * vec4(position, 1.0);
    if(clip.w <= 0.0)
        return vec3(0.0);
    vec2 uv = NdcToTargetUv(clip.xy / clip.w);
    if(any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))))
        return vec3(0.0);
    ivec2 size = textureSize(uPreviousScene, 0);
    return max(texelFetch(uPreviousScene, clamp(ivec2(uv * vec2(size)), ivec2(0), size - 1), 0).rgb, vec3(0.0));
}
#endif

// Cosine-weighted arc of a slice side from the normal's angle n to horizon
// angle h (the visibility integral's terms).
float HorizonArc(float h, float n, float cosNormal)
{
    return (cosNormal + 2.0 * h * sin(n) - cos(2.0 * h - n)) * 0.25;
}

float AmbientVisibility(ivec2 texel, vec3 position, vec3 view, vec3 normal,
    int directionIndex, float stepNoise, out vec3 indirect)
{
    indirect = vec3(0.0);
    float radius = uOcclusionParameters.x;
    vec2 uv = (vec2(texel) + 0.5) * uDepthSize.zw;
    float depth = DepthAt(texel);
    // Distance at which a sample stops counting, as XeGTAO's falloff.
    float falloffRange = 0.615 * radius;
    float falloffMul = -1.0 / falloffRange;
    float falloffAdd = (radius - falloffRange) / falloffRange + 1.0;
    float visibility = 0.0;
    for(int slice = 0; slice < kSliceCount; ++slice)
    {
        ivec2 lattice = kSliceDirections[directionIndex];
        ivec2 stride = slice == 0 ? lattice : ivec2(-lattice.y, lattice.x);
        float strideLength = length(vec2(stride));
        // Surface-parallel world direction of the screen direction at this depth.
        vec3 direction = normalize(Reconstruct(uv + vec2(stride) * uDepthSize.zw, depth) - position);
        float radiusPixels = length((ProjectUv(position + direction * radius).xy - uv) * uDepthSize.xy);
        radiusPixels = min(radiusPixels, uOcclusionParameters.y);
        if(radiusPixels < 2.0)
        {
            indirect = vec3(0.0);
            return 1.0;
        }
        vec3 orthoDirection = direction - dot(direction, view) * view;
        vec3 axis = normalize(cross(orthoDirection, view));
        vec3 projectedNormal = normal - axis * dot(normal, axis);
        float projectedLength = max(length(projectedNormal), 1e-4);
        float signNormal = dot(orthoDirection, projectedNormal) >= 0.0 ? 1.0 : -1.0;
        float cosNormal = saturate(dot(projectedNormal, view) / projectedLength);
        float n = signNormal * FastAcos(cosNormal);
        float lowHorizon0 = cos(n + kPi * 0.5), lowHorizon1 = cos(n - kPi * 0.5);
        float horizon0 = lowHorizon0, horizon1 = lowHorizon1;
        int multiple = 0;
        for(int step = 0; step < kStepsPerSide; ++step)
        {
            float s = (float(step) + stepNoise) / float(kStepsPerSide);
            multiple = max(multiple + 1, int(round(s * s * radiusPixels / strideLength)));
            vec3 delta0 = PositionAt(texel + stride * multiple) - position;
            vec3 delta1 = PositionAt(texel - stride * multiple) - position;
            float length0 = max(length(delta0), 1e-4), length1 = max(length(delta1), 1e-4);
            float cos0 = mix(lowHorizon0, dot(delta0, view) / length0, saturate(length0 * falloffMul + falloffAdd));
            float cos1 = mix(lowHorizon1, dot(delta1, view) / length1, saturate(length1 * falloffMul + falloffAdd));
#ifdef PRISTON_AO_INDIRECT
            // A sample that raises a side's horizon covers the arc it hides
            // with its own light.
            if(cos0 > horizon0)
            {
                float before = HorizonArc(n + clamp(FastAcos(horizon0) - n, -kPi * 0.5, kPi * 0.5), n, cosNormal);
                float after = HorizonArc(n + clamp(FastAcos(cos0) - n, -kPi * 0.5, kPi * 0.5), n, cosNormal);
                indirect += PreviousRadiance(position + delta0) * (abs(before - after) * projectedLength);
            }
            if(cos1 > horizon1)
            {
                float before = HorizonArc(n + clamp(-FastAcos(horizon1) - n, -kPi * 0.5, kPi * 0.5), n, cosNormal);
                float after = HorizonArc(n + clamp(-FastAcos(cos1) - n, -kPi * 0.5, kPi * 0.5), n, cosNormal);
                indirect += PreviousRadiance(position + delta1) * (abs(before - after) * projectedLength);
            }
#endif
            horizon0 = max(horizon0, cos0);
            horizon1 = max(horizon1, cos1);
        }
        projectedLength = mix(projectedLength, 1.0, 0.05);
        float h0 = n + clamp(-FastAcos(horizon1) - n, -kPi * 0.5, kPi * 0.5);
        float h1 = n + clamp(FastAcos(horizon0) - n, -kPi * 0.5, kPi * 0.5);
        float arc0 = (cosNormal + 2.0 * h0 * sin(n) - cos(2.0 * h0 - n)) * 0.25;
        float arc1 = (cosNormal + 2.0 * h1 * sin(n) - cos(2.0 * h1 - n)) * 0.25;
        visibility += projectedLength * (arc0 + arc1);
    }
    // Unclamped: a pixel's two slices scatter around the true value, and only
    // the filtered average over all directions converges to it.
    indirect /= float(kSliceCount);
    return visibility / float(kSliceCount);
}

// Marches toward the sun through the camera depth; a sample that lies behind
// the visible surface by less than the thickness is occluded.
float SunVisibility(vec3 position, vec3 normal, float distance, float stepNoise)
{
    vec3 toSun = uContactParameters.xyz;
    float fade = saturate(1.0 - distance / max(uFilterParameters.z, 1e-3));
    if(uContactParameters.w <= 0.0 || fade <= 0.0 || dot(normal, toSun) <= 0.0)
        return 1.0;
    float stepLength = uContactParameters.w / float(kContactSteps);
    // Leave the depth quantization of the surface itself.
    vec3 origin = position + normal * (distance * 0.002);
    for(int step = 0; step < kContactSteps; ++step)
    {
        vec3 sampleUv = ProjectUv(origin + toSun * (stepLength * (float(step) + stepNoise)));
        if(sampleUv.z <= 0.0 || any(lessThan(sampleUv.xy, vec2(0.0))) || any(greaterThan(sampleUv.xy, vec2(1.0))))
            break;
        ivec2 texel = ivec2(sampleUv.xy * uDepthSize.xy);
        float sceneDepth = DepthAt(texel);
        if(sceneDepth >= 1.0)
            continue;
        float rayDistance = length(origin + toSun * (stepLength * (float(step) + stepNoise)));
        float behind = rayDistance - length(PositionAt(texel));
        if(behind > distance * 0.001 && behind < uFilterParameters.y)
            return 1.0 - fade * (1.0 - float(step) / float(kContactSteps));
    }
    return 1.0;
}

#ifdef PRISTON_RAY_QUERY
const int kOcclusionRays = 4;
// Cosine-weighted rays against the frame's ray scene, with the falloff of the
// horizon search: a hit at distance t occludes saturate(t * mul + add), fully
// up to 0.385 radius and not at all beyond the radius. The rays reach
// geometry the camera depth does not show (overhangs, the far side of
// silhouettes). The sun's own ray already finds contact shadows.
float RayAmbientVisibility(vec3 position, vec3 normal, float distance, float rotation, float offset)
{
    float radius = uOcclusionParameters.x;
    float falloffRange = 0.615 * radius;
    float falloffMul = -1.0 / falloffRange;
    float falloffAdd = (radius - falloffRange) / falloffRange + 1.0;
    vec3 axis = abs(normal.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    vec3 tangentX = normalize(cross(axis, normal));
    vec3 tangentY = cross(normal, tangentX);
    // Leave the depth quantization of the reconstructed surface.
    vec3 origin = position + uRayParameters.xyz + normal * (distance * 0.002 + 0.05);
    float occlusion = 0.0;
    for(int ray = 0; ray < kOcclusionRays; ++ray)
    {
        float u = (float(ray) + offset) / float(kOcclusionRays);
        float angle = 6.28318530718 * (rotation + float(ray) * 0.618034);
        float r = sqrt(u);
        vec3 direction = tangentX * (r * cos(angle)) + tangentY * (r * sin(angle)) + normal * sqrt(max(1.0 - u, 0.0));
        float hit = TraceCasterDistance(origin, direction, radius, false);
        if(hit >= 0.0)
            occlusion += saturate(hit * falloffMul + falloffAdd);
    }
    return 1.0 - occlusion / float(kOcclusionRays);
}
#endif

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    // Alternate the represented full-resolution pixel of each 2x2 block.
    ivec2 texel = pixel * 2 + ivec2((pixel.x + pixel.y) & 1);
    float depth = DepthAt(texel);
    if(depth >= 1.0)
    {
        fragmentColor = vec4(1.0, 1.0, kOcclusionNoSurface, 1.0);
#ifdef PRISTON_AO_INDIRECT
        indirectColor = vec4(0.0);
#endif
        return;
    }
    vec3 position = PositionAt(texel);
    float distance = length(position);
    vec3 view = -position / max(distance, 1e-4);
    // Normal of the depth surface from the closer neighbour on each axis.
    vec3 left = PositionAt(texel - ivec2(1, 0)) - position, right = PositionAt(texel + ivec2(1, 0)) - position;
    vec3 down = PositionAt(texel - ivec2(0, 1)) - position, up = PositionAt(texel + ivec2(0, 1)) - position;
    vec3 dx = dot(right, right) < dot(left, left) ? right : -left;
    vec3 dy = dot(up, up) < dot(down, down) ? up : -down;
    vec3 normal = cross(dx, dy);
    normal = dot(normal, normal) > 1e-20 ? normalize(normal) : view;
    if(dot(normal, view) < 0.0)
        normal = -normal;
    int phase = int(uFilterParameters.w);
    int directionIndex = (int(Rank(pixel) * 8.0) + phase) & 7;
    float stepNoise = fract(Rank(pixel.yx + ivec2(1, 2)) + float(phase) * 0.618034);
    vec3 indirect = vec3(0.0);
#ifdef PRISTON_RAY_QUERY
    // The traced rays replace the horizons' occlusion, not their light.
    if(uIndirectParameters.x > 0.5)
        AmbientVisibility(texel, position, view, normal, directionIndex, stepNoise, indirect);
    fragmentColor = vec4(RayAmbientVisibility(position, normal, distance,
        fract(Rank(pixel) + float(phase) * 0.381966), stepNoise), 1.0, distance, 1.0);
#else
    fragmentColor = vec4(AmbientVisibility(texel, position, view, normal, directionIndex, stepNoise, indirect),
        SunVisibility(position, normal, distance, stepNoise), distance, 1.0);
#endif
#ifdef PRISTON_AO_INDIRECT
    indirectColor = vec4(indirect, 1.0);
#endif
}
