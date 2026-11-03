#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "rain_interface.glsl"

layout(location = 0) in vec4 vColor;
layout(location = 1) in vec3 vWorld;
layout(location = 2) in vec3 vShape;
layout(location = 3) in float vAge;
layout(location = 0) out vec4 fragmentColor;

// The highest surface over a point while the map covers it; kNoSurface elsewhere.
float SurfaceAt(vec3 world)
{
    if(uOcclusion.w < 0.5)
        return kNoSurface;
    vec2 cells = world.xz / uOcclusion.z;
    vec2 fromCentre = abs(cells - uOcclusion.xy / uOcclusion.z);
    if(max(fromCentre.x, fromCentre.y) >= uRainOutput.z * 0.5 - 1.0)
        return kNoSurface;
    int mask = int(uRainOutput.z) - 1;
    ivec2 texel = ivec2(floor(cells)) & mask;
    return texelFetch(uOcclusionMap, texel.y * int(uRainOutput.z) + texel.x).r;
}

vec4 Output(vec3 rgb, float alpha)
{
    vec3 light = uRainColor.rgb * rgb;
    return vec4(uRainOutput.w > 0.5 ? light : LinearToSrgb(min(light, vec3(1.0))), alpha);
}

#ifdef PRISTON_RAIN_SPLASH
// The ring's share of a splash's opacity and how thin it is, and the spray's droplets and how small each is in the quad.
const float kSplashRing = 0.6;
const float kSplashRingSharpness = 300.0;
const int kSplashDroplets = 4;
const float kSplashDropletSharpness = 220.0;

void main()
{
    float age = vAge;
    float alpha = 0.0;
    if(vShape.z < 0.5)
    {
        // A thin, faint ring spreading to the quad's edge.
        float ring = length(vShape.xy) - mix(0.15, 0.95, age);
        alpha = exp(-ring * ring * kSplashRingSharpness) * (1.0 - age) * kSplashRing;
    }
    else
    {
        // Droplets thrown from the quad's foot (y -1) on arcs that spread sideways, rise and fall back: fine points,
        // not a blob.
        for(int k = 0; k < kSplashDroplets; ++k)
        {
            float side = (float(k) - float(kSplashDroplets - 1) * 0.5) / float(kSplashDroplets);
            vec2 droplet = vec2(side * 1.6 * age, -1.0 + (1.6 - abs(side)) * 4.0 * age * (1.0 - age));
            vec2 d = vShape.xy - droplet;
            alpha += exp(-dot(d, d) * kSplashDropletSharpness);
        }
        alpha *= 1.0 - age * age;
    }
    fragmentColor = Output(vColor.rgb, uRainColor.a * vColor.a * alpha);
}
#else
void main()
{
    if(vWorld.y < SurfaceAt(vWorld))
        discard;
    // Round across the streak, brightest a little behind the head.
    float across = 1.0 - vShape.x * vShape.x;
    float along = smoothstep(0.0, 0.15, vShape.y) * (1.0 - vShape.y * 0.6);
    fragmentColor = Output(vColor.rgb, uRainColor.a * vColor.a * across * along);
}
#endif
