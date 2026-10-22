// Shared by every program. Sources follow the Direct3D conventions: clip depth
// in [0, 1], render-target texture coordinates with v = 0 at the top row, and
// window coordinates and screen-space derivatives that grow downward.
// PristonShaderCompiler converts OpenGL clip depth (SPIRV-Cross fixup_clipspace);
// the helpers below express the remaining OpenGL differences. Vulkan follows the
// Direct3D conventions (its viewport is flipped to make clip y point up). The
// compiler defines PRISTON_D3D11, PRISTON_OPENGL or PRISTON_VULKAN, and
// PRISTON_VERTEX_SHADER or PRISTON_FRAGMENT_SHADER.

#ifdef PRISTON_VULKAN
#define PRISTON_VERTEX_INDEX gl_VertexIndex
#else
#define PRISTON_VERTEX_INDEX gl_VertexID
#endif

float saturate(float value) { return clamp(value, 0.0, 1.0); }
vec2 saturate(vec2 value) { return clamp(value, 0.0, 1.0); }
vec3 saturate(vec3 value) { return clamp(value, 0.0, 1.0); }
vec4 saturate(vec4 value) { return clamp(value, 0.0, 1.0); }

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

// Rendered targets store their top row first in Direct3D and last in OpenGL.
#ifdef PRISTON_OPENGL
const float kTargetUvScaleY = 0.5;
#else
const float kTargetUvScaleY = -0.5;
#endif
vec2 NdcToTargetUv(vec2 ndc)
{
    return ndc * vec2(0.5, kTargetUvScaleY) + 0.5;
}

#ifdef PRISTON_FRAGMENT_SHADER
// Screen-space derivative toward the next row below.
#ifdef PRISTON_OPENGL
#define ScreenDdy(value) (-dFdy(value))
#else
#define ScreenDdy(value) dFdy(value)
#endif

// Normalized device coordinates (y up) of this fragment in a viewport of size.
vec2 FragmentNdc(vec2 size)
{
#ifdef PRISTON_OPENGL
    return gl_FragCoord.xy / size * 2.0 - 1.0;
#else
    return vec2(gl_FragCoord.x / size.x * 2.0 - 1.0, 1.0 - gl_FragCoord.y / size.y * 2.0);
#endif
}
#endif
