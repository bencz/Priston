#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

// Volumetric light: light scattered toward the camera by height fog along
// each view ray. Sunlight is marched through the directional cascades (light
// shafts through foliage and buildings); lamps add their halos in closed form.
// Pass 0 evaluates at half resolution with samples jittered per frame; pass 2
// accumulates it over frames by reprojection (Etervale's volumetric history);
// pass 1 adds the accumulated light to the resolved scene with a depth-aware
// upsample. The classic per-draw fog keeps its extinction; this adds only
// in-scattering.
// VolumetricConstants mirrors VolumetricShaderConstants (render/shared/PassConstants.h).
layout(std140, binding = 0) uniform VolumetricConstants
{
    // Camera-relative Direct3D clip -> camera-relative world position.
    mat4 uInverseViewProjection;
    // World -> light clip of the near, middle and far cascades.
    mat4 uLightViewProjection[3];
    // xyz camera position; w pass (0 march, 1 composite, 2 accumulate).
    vec4 uCamera;
    // xyz receiver coverage of each cascade; w noise phase.
    vec4 uCascadeCoverage;
    // xyz unit vector toward the sun; w Henyey-Greenstein anisotropy.
    vec4 uToSun;
    // rgb scattered sunlight; w density at the ground.
    vec4 uSunlight;
    // x height falloff per unit, y ground height, z longest ray, w steps.
    vec4 uFog;
    // xy camera depth size, zw its reciprocal.
    vec4 uDepthSize;
    // Lamps: xyz world position, w range.
    vec4 uLampPositionRange[16];
    // rgb scattered light per unit density and falloff integral; w zero for
    // the classic falloff, otherwise the photometric falloff's nearest distance.
    vec4 uLampColor[16];
    // x lamp count.
    vec4 uLamps;
    // Camera-relative clip of this frame -> clip of the previous frame.
    mat4 uReprojection;
    // x one when the history continues the view, y the current frame's weight.
    vec4 uTemporal;
};
layout(binding = 0) uniform sampler2D uScene;
layout(binding = 1) uniform sampler2D uDepth;
layout(binding = 2) uniform sampler2D uScattering;
layout(binding = 3) uniform sampler2D uCascade0;
layout(binding = 4) uniform sampler2D uCascade1;
layout(binding = 5) uniform sampler2D uCascade2;
layout(binding = 6) uniform sampler2D uHistory;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 fragmentColor;

const float kPi = 3.14159265359;

vec3 Reconstruct(vec2 uv, float depth)
{
    vec4 position = uInverseViewProjection * vec4((uv - 0.5) / vec2(0.5, kTargetUvScaleY), depth, 1.0);
    return position.xyz / position.w;
}

float CascadeTest(sampler2D map, vec3 projected)
{
    ivec2 size = textureSize(map, 0);
    ivec2 texel = clamp(ivec2(NdcToTargetUv(projected.xy) * vec2(size)), ivec2(0), size - 1);
    return projected.z <= texelFetch(map, texel, 0).r ? 1.0 : 0.0;
}

// Sun visibility at distance t along a view ray, from the first cascade that
// covers the point. A ray's light-clip position is affine in t (origin plus t
// times direction, both transformed once per ray), so a step costs no matrix
// product.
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

// Light the lamps scatter toward the camera along the ray [0, rayLength], in
// closed form: an isotropic phase and, per lamp, the density where the ray
// passes closest to it. Along the ray the squared distance to a lamp is
// h^2 + s^2; inside its range the classic falloff 1 - d^2/r^2 integrates to a
// polynomial and the photometric 1/d^2 (less 1/r^2, which ends it at the
// range) to an arctangent.
vec3 LampScattering(vec3 direction, float rayLength)
{
    vec3 light = vec3(0.0);
    int count = int(uLamps.x + 0.5);
    for(int i = 0; i < 16; ++i)
    {
        if(i >= count)
            break;
        vec4 lamp = uLampPositionRange[i];
        vec3 toLamp = lamp.xyz - uCamera.xyz;
        float along = dot(toLamp, direction);
        float r2 = lamp.w * lamp.w;
        float h2 = max(dot(toLamp, toLamp) - along * along, 0.0);
        if(h2 >= r2)
            continue;
        float chord = sqrt(r2 - h2);
        float a = max(-along, -chord), b = min(rayLength - along, chord);
        if(b <= a)
            continue;
        float integral;
        if(uLampColor[i].w > 0.0)
        {
            float h = sqrt(max(h2, uLampColor[i].w * uLampColor[i].w));
            integral = (atan(b / h) - atan(a / h)) / h - (b - a) / r2;
        }
        else
            integral = (b - a) * (1.0 - h2 / r2) - (b * b * b - a * a * a) / (3.0 * r2);
        float y = uCamera.y + direction.y * (along + clamp(0.0, a, b));
        float density = uSunlight.w * exp(-max(y - uFog.y, 0.0) * uFog.x);
        light += uLampColor[i].rgb * (density * max(integral, 0.0));
    }
    return light;
}

vec3 Scattering(ivec2 pixel)
{
    // The full-resolution pixel this texel stands for.
    ivec2 texel = min(pixel * 2 + ivec2((pixel.x + pixel.y) & 1), ivec2(uDepthSize.xy) - 1);
    vec2 uv = (vec2(texel) + 0.5) * uDepthSize.zw;
    float depth = texelFetch(uDepth, texel, 0).r;
    // The near-plane point gives a stable direction; reconstruction at depths
    // close to 1 loses the sign of w.
    vec3 direction = normalize(Reconstruct(uv, 0.0));
    float distance = depth < 1.0 ? min(length(Reconstruct(uv, depth)), uFog.z) : uFog.z;
    float cosine = dot(direction, uToSun.xyz);
    float g = uToSun.w;
    float phase = (1.0 - g * g) / (4.0 * kPi * pow(max(1.0 + g * g - 2.0 * g * cosine, 1e-4), 1.5));
    int steps = int(uFog.w);
    float noise = fract(52.9829189 * fract(dot(vec2(pixel) + uCascadeCoverage.w * 5.588238, vec2(0.06711056, 0.00583715))));
    // Stratified samples at t = distance * u^2 (weight dt/du), denser near the
    // camera where the nearby casters' shafts are narrow.
    vec4 cascadeOrigin[3], cascadeDirection[3];
    for(int cascade = 0; cascade < 3; ++cascade)
    {
        cascadeOrigin[cascade] = uLightViewProjection[cascade] * vec4(uCamera.xyz, 1.0);
        cascadeDirection[cascade] = uLightViewProjection[cascade] * vec4(direction, 0.0);
    }
    float light = 0.0;
    float transmittance = 1.0;
    for(int i = 0; i < steps; ++i)
    {
        float u = (float(i) + noise) / float(steps);
        float t = distance * u * u;
        float density = uSunlight.w * exp(-max(uCamera.y + direction.y * t - uFog.y, 0.0) * uFog.x);
        float opticalDepth = density * 2.0 * distance * u / float(steps);
        light += transmittance * opticalDepth * SunVisibility(cascadeOrigin, cascadeDirection, t);
        transmittance *= exp(-opticalDepth);
    }
    float rayLength = depth < 1.0 ? length(Reconstruct(uv, depth)) : 1e30;
    return uSunlight.rgb * phase * light + LampScattering(direction, rayLength);
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    if(uCamera.w < 0.5)
    {
        ivec2 texel = min(pixel * 2 + ivec2((pixel.x + pixel.y) & 1), ivec2(uDepthSize.xy) - 1);
        float depth = texelFetch(uDepth, texel, 0).r;
        fragmentColor = vec4(Scattering(pixel), depth);
        return;
    }
    if(uCamera.w > 1.5)
    {
        // The history at this texel's point in the previous frame, clamped to
        // the current neighbourhood so that moved casters leave no trails.
        vec4 current = texelFetch(uScattering, pixel, 0);
        ivec2 last = textureSize(uScattering, 0) - 1;
        vec3 lower = current.rgb, upper = current.rgb;
        for(int y = -1; y <= 1; ++y)
            for(int x = -1; x <= 1; ++x)
            {
                vec3 tap = texelFetch(uScattering, clamp(pixel + ivec2(x, y), ivec2(0), last), 0).rgb;
                lower = min(lower, tap);
                upper = max(upper, tap);
            }
        ivec2 texel = min(pixel * 2 + ivec2((pixel.x + pixel.y) & 1), ivec2(uDepthSize.xy) - 1);
        vec2 uv = (vec2(texel) + 0.5) * uDepthSize.zw;
        vec4 previous = uReprojection * vec4((uv - 0.5) / vec2(0.5, kTargetUvScaleY), current.a, 1.0);
        vec2 previousUv = NdcToTargetUv(previous.xy / previous.w);
        if(uTemporal.x < 0.5 || previous.w <= 0.0 || any(lessThan(previousUv, vec2(0.0))) ||
            any(greaterThan(previousUv, vec2(1.0))))
        {
            fragmentColor = current;
            return;
        }
        ivec2 historySize = textureSize(uHistory, 0);
        vec3 history = texelFetch(uHistory, min(ivec2(previousUv * vec2(historySize)), historySize - 1), 0).rgb;
        fragmentColor = vec4(mix(clamp(history, lower, upper), current.rgb, uTemporal.y), current.a);
        return;
    }
    // Composite: the four nearest half-resolution texels, weighted by how well
    // their depth matches this pixel's, so that light does not bleed across
    // silhouettes.
    vec4 scene = texelFetch(uScene, pixel, 0);
    float depth = texelFetch(uDepth, pixel, 0).r;
    ivec2 last = textureSize(uScattering, 0) - 1;
    vec2 coordinate = gl_FragCoord.xy * 0.5 - 0.5;
    ivec2 base = ivec2(floor(coordinate));
    vec2 f = coordinate - vec2(base);
    vec3 sum = vec3(0.0);
    float total = 0.0;
    for(int i = 0; i < 4; ++i)
    {
        ivec2 offset = ivec2(i & 1, i >> 1);
        vec4 tap = texelFetch(uScattering, clamp(base + offset, ivec2(0), last), 0);
        float bilinear = (offset.x == 1 ? f.x : 1.0 - f.x) * (offset.y == 1 ? f.y : 1.0 - f.y);
        float weight = (bilinear + 0.001) / (1.0 + 2000.0 * abs(tap.a - depth));
        sum += tap.rgb * weight;
        total += weight;
    }
    fragmentColor = vec4(scene.rgb + sum / total, scene.a);
}
