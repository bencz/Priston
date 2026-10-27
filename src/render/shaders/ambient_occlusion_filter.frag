#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "ambient_occlusion_interface.glsl"

// Depth-aware 4x4 box over the half-resolution result: the half-weighted
// border makes it span exactly one period of the ordered sampling pattern.
// The averaged visibility then takes XeGTAO's final power and the distance
// fade; the indirect light (PRISTON_AO_INDIRECT) the same box and fade.
layout(binding = 0) uniform sampler2D uRawOcclusion;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 fragmentColor;
#ifdef PRISTON_AO_INDIRECT
layout(binding = 1) uniform sampler2D uRawIndirect;
layout(location = 1) out vec4 indirectColor;
#endif

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    ivec2 last = textureSize(uRawOcclusion, 0) - 1;
    vec4 center = texelFetch(uRawOcclusion, pixel, 0);
    if(center.z >= kOcclusionNoSurface)
    {
        fragmentColor = center;
#ifdef PRISTON_AO_INDIRECT
        indirectColor = vec4(0.0);
#endif
        return;
    }
    float tolerance = uFilterParameters.x * center.z;
    vec2 sum = vec2(0.0);
    vec3 indirect = vec3(0.0);
    float total = 0.0;
    for(int y = -2; y <= 2; ++y)
        for(int x = -2; x <= 2; ++x)
        {
            vec4 tap = texelFetch(uRawOcclusion, clamp(pixel + ivec2(x, y), ivec2(0), last), 0);
            float weight = (abs(x) == 2 ? 0.5 : 1.0) * (abs(y) == 2 ? 0.5 : 1.0) *
                saturate(1.0 - abs(tap.z - center.z) / tolerance);
            sum += tap.xy * weight;
#ifdef PRISTON_AO_INDIRECT
            indirect += texelFetch(uRawIndirect, clamp(pixel + ivec2(x, y), ivec2(0), last), 0).rgb * weight;
#endif
            total += weight;
        }
    vec2 visibility = sum / total;
    float ambient = max(pow(saturate(visibility.x), 2.2), 0.03);
    float fade = saturate((center.z - uOcclusionParameters.z) /
        max(uOcclusionParameters.w - uOcclusionParameters.z, 1e-3));
    fragmentColor = vec4(mix(ambient, 1.0, fade), visibility.y, center.z, 1.0);
#ifdef PRISTON_AO_INDIRECT
    indirectColor = vec4(indirect / total * (1.0 - fade), 1.0);
#endif
}
