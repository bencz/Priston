#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

// Volumetric light: light scattered toward the camera by height fog, in a
// froxel grid of the view (columns of screen tiles, slices exponentially
// spaced from the camera). One fragment per column runs through its slices.
// PRISTON_VOLUMETRIC_SCATTER evaluates each froxel at a point jittered per
// frame: sunlight through the directional cascades, lamps through their
// point-shadow faces. PRISTON_VOLUMETRIC_RESOLVE blends the previous frame's
// result at the froxel's centre (the mean of the frames so far, then a moving
// average), clamped to the neighbouring froxels of this frame (changed light
// and moved casters leave no trails), stores it as the next frame's history
// and integrates it front to back to each slice's far boundary. Without either,
// the resolved scene at each pixel's distance is attenuated by the integrated
// transmittance and the integrated light is added.
// VolumetricConstants mirrors VolumetricShaderConstants (render/shared/PassConstants.h).
layout(std140, binding = 0) uniform VolumetricConstants
{
    // Camera-relative clip -> camera-relative world position.
    mat4 uInverseViewProjection;
    // World -> light clip of the near, middle and far cascades.
    mat4 uLightViewProjection[3];
    // Camera-relative world position -> the previous frame's clip.
    mat4 uPreviousViewProjection;
    // xyz camera position.
    vec4 uCamera;
    // xyz receiver coverage of each cascade; w noise phase.
    vec4 uCascadeCoverage;
    // xyz unit vector toward the sun; w Henyey-Greenstein anisotropy.
    vec4 uToSun;
    // rgb scattered sunlight; w density at the ground.
    vec4 uSunlight;
    // x height falloff per unit, y ground height, z sunlit distance, w grid's far distance.
    vec4 uFog;
    // xy scene size, zw its reciprocal.
    vec4 uDepthSize;
    // x columns, y rows, z slices, w log(far / near distance).
    vec4 uGrid;
    // xyz previous camera position minus the camera's; w one when the history continues the view.
    vec4 uPrevious;
    // x grid's near distance, y the current frame's weight, z point-shadow near plane, w its texel size.
    vec4 uFroxel;
    // Lamps: xyz world position, w range.
    vec4 uLampPositionRange[16];
    // rgb scattered light per unit density and falloff; w the photometric
    // falloff's nearest distance, or minus the core distance of a classic lamp.
    vec4 uLampColor[16];
    // x point-shadow slot plus one (zero: none), y its strength, z its range.
    vec4 uLampShadow[16];
    // x lamp count.
    vec4 uLamps;
};
layout(binding = 0) uniform sampler2D uScene;
layout(binding = 1) uniform sampler2D uDepth;
layout(binding = 2) uniform sampler3D uIntegrated;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 fragmentColor;

vec3 Reconstruct(vec2 uv, float depth)
{
    vec4 position = uInverseViewProjection * vec4((uv - 0.5) / vec2(0.5, kTargetUvScaleY), depth, 1.0);
    return position.xyz / position.w;
}

float SliceDistance(float slice)
{
    return uFroxel.x * exp(uGrid.w * slice / uGrid.z);
}

#ifdef PRISTON_VOLUMETRIC_SCATTER
layout(binding = 3) uniform sampler2D uCascade0;
layout(binding = 4) uniform sampler2D uCascade1;
layout(binding = 5) uniform sampler2D uCascade2;
layout(binding = 7) uniform sampler2DArray uPointShadowAtlas;
layout(binding = 8, rgba16f) uniform writeonly image3D uScatteringOut;

const float kPi = 3.14159265359;

float CascadeTest(sampler2D map, vec3 projected)
{
    ivec2 size = textureSize(map, 0);
    ivec2 texel = clamp(ivec2(NdcToTargetUv(projected.xy) * vec2(size)), ivec2(0), size - 1);
    return projected.z <= texelFetch(map, texel, 0).r ? 1.0 : 0.0;
}

// Sun visibility at distance t along a column's ray, from the first cascade
// that covers the point. The ray's light-clip position is affine in t (origin
// plus t times direction, both transformed once per column).
float SunVisibility(vec4 cascadeOrigin[3], vec4 cascadeDirection[3], float t)
{
    for(int cascade = 0; cascade < 3; ++cascade)
    {
        vec4 clip = cascadeOrigin[cascade] + cascadeDirection[cascade] * t;
        vec3 projected = clip.xyz / clip.w;
        if(max(abs(projected.x), abs(projected.y)) >= uCascadeCoverage[cascade] ||
            projected.z < 0.0 || projected.z > 1.0)
            continue;
        if(cascade == 0) return CascadeTest(uCascade0, projected);
        if(cascade == 1) return CascadeTest(uCascade1, projected);
        return CascadeTest(uCascade2, projected);
    }
    return 1.0;
}

// One depth comparison in the lamp's point-shadow face toward offset (the
// point minus the lamp), as point_shadow.glsl projects its faces.
float LampShadow(int slot, vec3 offset, float range)
{
    vec3 a = abs(offset);
    int face;
    vec2 projected;
    float depth;
    if(a.x >= a.y && a.x >= a.z)
    {
        face = offset.x >= 0.0 ? 0 : 1;
        projected = vec2(offset.x >= 0.0 ? -offset.z : offset.z, offset.y);
        depth = a.x;
    }
    else if(a.y >= a.z)
    {
        face = offset.y >= 0.0 ? 2 : 3;
        projected = vec2(offset.x, offset.y >= 0.0 ? -offset.z : offset.z);
        depth = a.y;
    }
    else
    {
        face = offset.z >= 0.0 ? 4 : 5;
        projected = vec2(offset.z >= 0.0 ? offset.x : -offset.x, offset.y);
        depth = a.z;
    }
    float nearPlane = uFroxel.z;
    if(depth <= nearPlane || depth >= range) return 1.0;
    float reference = range / (range - nearPlane) * (1.0 - nearPlane / depth) - 0.000002;
    int resolution = int(1.0 / uFroxel.w + 0.5);
    ivec2 texel = clamp(ivec2(NdcToTargetUv(projected / depth) * float(resolution)), ivec2(0), ivec2(resolution - 1));
    return reference <= texelFetch(uPointShadowAtlas, ivec3(texel, slot * 6 + face), 0).r ? 1.0 : 0.0;
}

// Light the lamps scatter per unit density at a camera-relative position:
// an isotropic phase, each lamp's falloff and its shadow. A classic lamp's
// falloff is windowed by the inverse square beyond its core, so the air glows
// around the lamp rather than through its whole range.
vec3 LampLight(vec3 position)
{
    vec3 light = vec3(0.0);
    int count = int(uLamps.x + 0.5);
    for(int i = 0; i < 16; ++i)
    {
        if(i >= count)
            break;
        vec4 lamp = uLampPositionRange[i];
        vec3 offset = position - (lamp.xyz - uCamera.xyz);
        float d2 = dot(offset, offset);
        float r2 = lamp.w * lamp.w;
        if(d2 >= r2)
            continue;
        float nearest = uLampColor[i].w;
        float falloff = nearest > 0.0 ? 1.0 / max(d2, nearest * nearest) - 1.0 / r2 :
            (1.0 - d2 / r2) * min(nearest * nearest / max(d2, 1e-6), 1.0);
        int slot = int(uLampShadow[i].x + 0.5) - 1;
        float visibility = slot >= 0 ? mix(1.0, LampShadow(slot, offset, uLampShadow[i].z), uLampShadow[i].y) : 1.0;
        light += uLampColor[i].rgb * (max(falloff, 0.0) * visibility);
    }
    return light;
}

float Halton(int index, int base)
{
    float f = 1.0, result = 0.0;
    for(int i = index; i > 0; i /= base)
    {
        f /= float(base);
        result += f * float(i % base);
    }
    return result;
}

void main()
{
    ivec2 column = ivec2(gl_FragCoord.xy);
    int phase = int(uCascadeCoverage.w + 0.5);
    // A point jittered per frame within the column's tile and, offset per
    // column, within each slice; the history integrates it.
    float noise = InterleavedGradientNoise(vec2(column));
    vec3 jitter = vec3(Halton(phase + 1, 2), Halton(phase + 1, 3), fract(Halton(phase + 1, 5) + noise)) - 0.5;
    vec2 uv = (vec2(column) + 0.5 + jitter.xy) / uGrid.xy;
    // The near-plane point gives a stable direction.
    vec3 direction = normalize(Reconstruct(uv, 0.0));
    float g = uToSun.w;
    float sunPhase = (1.0 - g * g) /
        (4.0 * kPi * pow(max(1.0 + g * g - 2.0 * g * dot(direction, uToSun.xyz), 1e-4), 1.5));
    vec3 sun = uSunlight.rgb * sunPhase;
    bool sunlit = max(sun.r, max(sun.g, sun.b)) > 0.0;
    vec4 cascadeOrigin[3], cascadeDirection[3];
    for(int cascade = 0; cascade < 3; ++cascade)
    {
        cascadeOrigin[cascade] = uLightViewProjection[cascade] * vec4(uCamera.xyz, 1.0);
        cascadeDirection[cascade] = uLightViewProjection[cascade] * vec4(direction, 0.0);
    }
    int slices = int(uGrid.z + 0.5);
    for(int slice = 0; slice < 128; ++slice)
    {
        if(slice >= slices)
            break;
        float t = SliceDistance(float(slice) + 0.5 + jitter.z);
        vec3 position = direction * t;
        float density = uSunlight.w * exp(-max(uCamera.y + position.y - uFog.y, 0.0) * uFog.x);
        vec3 light = LampLight(position);
        if(sunlit && t < uFog.z)
            light += sun * SunVisibility(cascadeOrigin, cascadeDirection, t);
        imageStore(uScatteringOut, ivec3(column, slice), vec4(density * light, density));
    }
    fragmentColor = vec4(0.0);
}
#elif defined(PRISTON_VOLUMETRIC_RESOLVE)
layout(binding = 3) uniform sampler3D uScattering;
layout(binding = 6) uniform sampler3D uHistory;
layout(binding = 8, rgba16f) uniform writeonly image3D uHistoryOut;
layout(binding = 9, rgba16f) uniform writeonly image3D uIntegratedOut;

void main()
{
    ivec2 column = ivec2(gl_FragCoord.xy);
    vec3 direction = normalize(Reconstruct((vec2(column) + 0.5) / uGrid.xy, 0.0));
    ivec3 last = ivec3(uGrid.xyz + 0.5) - 1;
    vec3 inscattered = vec3(0.0);
    float transmittance = 1.0;
    for(int slice = 0; slice < 128; ++slice)
    {
        if(slice > last.z)
            break;
        ivec3 cell = ivec3(column, slice);
        vec4 current = texelFetch(uScattering, cell, 0);
        vec3 scattering = current.rgb;
        // Frames accumulated so far: the weight is their reciprocal down to the
        // current frame's weight, so that a new history is the plain mean.
        float frames = 1.0;
        if(uPrevious.w > 0.5)
        {
            // The froxel's centre in the previous frame's grid.
            vec3 position = direction * SliceDistance(float(slice) + 0.5);
            vec4 previous = uPreviousViewProjection * vec4(position, 1.0);
            vec3 coordinate = vec3(NdcToTargetUv(previous.xy / max(previous.w, 1e-6)),
                log(max(length(position - uPrevious.xyz), 1e-3) / uFroxel.x) / uGrid.w);
            if(previous.w > 0.0 && all(greaterThanEqual(coordinate, vec3(0.0))) &&
                all(lessThanEqual(coordinate, vec3(1.0))))
            {
                // The froxel and its six face neighbours.
                vec3 lower = scattering, upper = scattering;
                for(int axis = 0; axis < 3; ++axis)
                    for(int side = -1; side <= 1; side += 2)
                    {
                        ivec3 offset = ivec3(0);
                        offset[axis] = side;
                        vec3 tap = texelFetch(uScattering, clamp(cell + offset, ivec3(0), last), 0).rgb;
                        lower = min(lower, tap);
                        upper = max(upper, tap);
                    }
                // Widened by half its extent: this frame's single jittered
                // samples bound it, and the history's noise stays out of it.
                vec3 margin = 0.5 * (upper - lower);
                vec4 history = textureLod(uHistory, coordinate, 0.0);
                frames = min(history.a + 1.0, 1.0 / uFroxel.y);
                scattering = mix(clamp(history.rgb, lower - margin, upper + margin), scattering, 1.0 / frames);
            }
        }
        imageStore(uHistoryOut, cell, vec4(scattering, frames));
        // Integrated over the slice with its own extinction (energy conserving).
        float density = current.a;
        float depth = SliceDistance(float(slice) + 1.0) - SliceDistance(float(slice));
        float slab = exp(-density * depth);
        inscattered += transmittance * scattering * (density > 1e-9 ? (1.0 - slab) / density : depth);
        transmittance *= slab;
        imageStore(uIntegratedOut, cell, vec4(inscattered, transmittance));
    }
    fragmentColor = vec4(0.0);
}
#else
void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec4 scene = texelFetch(uScene, pixel, 0);
    float depth = texelFetch(uDepth, pixel, 0).r;
    vec2 uv = (vec2(pixel) + 0.5) * uDepthSize.zw;
    float distance = depth < 1.0 ? min(length(Reconstruct(uv, depth)), uFog.w) : uFog.w;
    // The slice boundary at this distance: slice k stores the light up to
    // boundary k + 1; nearer than the first boundary the light fades to zero.
    float boundary = log(max(distance, 1e-3) / uFroxel.x) / uGrid.w * uGrid.z;
    vec4 integrated = textureLod(uIntegrated, vec3(uv, (boundary - 0.5) / uGrid.z), 0.0);
    float near = saturate(boundary);
    fragmentColor = vec4(scene.rgb * mix(1.0, integrated.a, near) + integrated.rgb * near, scene.a);
}
#endif
