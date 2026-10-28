// Shared by every program. Clip depth is in [0, 1] and clip y points up (the
// Vulkan viewport is flipped); render-target texture coordinates have v = 0 at
// the top row, and window coordinates and screen-space derivatives grow
// downward. The compiler defines PRISTON_VERTEX_SHADER or
// PRISTON_FRAGMENT_SHADER.

float saturate(float value) { return clamp(value, 0.0, 1.0); }
vec2 saturate(vec2 value) { return clamp(value, 0.0, 1.0); }
vec3 saturate(vec3 value) { return clamp(value, 0.0, 1.0); }
vec4 saturate(vec4 value) { return clamp(value, 0.0, 1.0); }

// Rec. 709 luminance of a linear colour.
float Luminance(vec3 linear) { return dot(linear, vec3(0.2126, 0.7152, 0.0722)); }

// Interleaved gradient noise (Jimenez 2014) of a pixel position, in [0, 1).
float InterleavedGradientNoise(vec2 position)
{
    return fract(52.9829189 * fract(dot(position, vec2(0.06711056, 0.00583715))));
}

// Exact sRGB transfer functions; values above one follow the power segment, so
// high-dynamic-range colors survive a round trip. Negative input is zero.
vec3 LinearToSrgb(vec3 linear)
{
    linear = max(linear, vec3(0.0));
    return mix(1.055 * pow(linear, vec3(1.0 / 2.4)) - 0.055, 12.92 * linear, lessThanEqual(linear, vec3(0.0031308)));
}
vec3 SrgbToLinear(vec3 encoded)
{
    encoded = max(encoded, vec3(0.0));
    return mix(pow((encoded + 0.055) / 1.055, vec3(2.4)), encoded / 12.92, lessThanEqual(encoded, vec3(0.04045)));
}

// Rendered targets store their top row first: v grows as NDC y falls.
const float kTargetUvScaleY = -0.5;
vec2 NdcToTargetUv(vec2 ndc)
{
    return ndc * vec2(0.5, kTargetUvScaleY) + 0.5;
}

#ifdef PRISTON_FRAGMENT_SHADER
// Screen-space derivative toward the next row below.
#define ScreenDdy(value) dFdy(value)

// Normalized device coordinates (y up) of this fragment in a viewport of size.
vec2 FragmentNdc(vec2 size)
{
    return vec2(gl_FragCoord.x / size.x * 2.0 - 1.0, 1.0 - gl_FragCoord.y / size.y * 2.0);
}
#endif
