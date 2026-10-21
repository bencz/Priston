#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

// Environment probe filtering. The source cube holds the captured backdrop as
// linear half-float radiance, like the scene target.
// EnvironmentConstants mirrors EnvironmentShaderConstants (render/shared/PassConstants.h).
layout(std140, binding = 0) uniform EnvironmentConstants
{
    // x face, y perceptual roughness, z source mip count, w pass (0 specular, 1 irradiance).
    vec4 uParameters;
    // x target size, y source base size.
    vec4 uSizes;
};
layout(binding = 0) uniform samplerCube uSourceCube;
layout(location = 0) out vec4 fragmentColor;
const float kPi = 3.14159265359;
// Mirrors CubeFaceDirection in render/shared/EnvironmentProbe.cpp; gl_FragCoord.y
// counts rows from the first row in memory in both renderers.
vec3 FaceDirection(int face, vec2 st)
{
    float u = 2.0 * st.x - 1.0, v = 2.0 * st.y - 1.0;
    vec3 direction = face == 0 ? vec3(1.0, -v, -u) : face == 1 ? vec3(-1.0, -v, u) :
        face == 2 ? vec3(u, 1.0, v) : face == 3 ? vec3(u, -1.0, -v) :
        face == 4 ? vec3(u, -v, 1.0) : vec3(-u, -v, -1.0);
    return normalize(direction);
}
float RadicalInverse(uint bits)
{
    bits = (bits << 16u) | (bits >> 16u);
    bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
    bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
    bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
    bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
    return float(bits) * 2.3283064365386963e-10;
}
vec2 Hammersley(uint index, uint count)
{
    return vec2((float(index) + 0.5) / float(count), RadicalInverse(index));
}
void Basis(vec3 n, out vec3 t, out vec3 b)
{
    vec3 up = abs(n.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    t = normalize(cross(up, n));
    b = cross(n, t);
}
// RGBA: a local probe's alpha is its coverage, premultiplied into its color.
vec4 Specular(vec3 n, float roughness)
{
    if(roughness <= 0.0)
        return textureLod(uSourceCube, n, 0.0);
    const uint count = 64u;
    float a = roughness * roughness, a2 = a * a;
    vec3 t, b;
    Basis(n, t, b);
    float texelAngle = 4.0 * kPi / (6.0 * uSizes.y * uSizes.y);
    vec4 sum = vec4(0.0);
    float weight = 0.0;
    for(uint i = 0u; i < count; ++i)
    {
        vec2 xi = Hammersley(i, count);
        float phi = 2.0 * kPi * xi.x;
        float cosTheta = sqrt((1.0 - xi.y) / (1.0 + (a2 - 1.0) * xi.y));
        float sinTheta = sqrt(max(0.0, 1.0 - cosTheta * cosTheta));
        vec3 h = normalize(t * (sinTheta * cos(phi)) + b * (sinTheta * sin(phi)) + n * cosTheta);
        vec3 l = 2.0 * dot(n, h) * h - n;
        float nl = dot(n, l);
        if(nl <= 0.0)
            continue;
        float nh = clamp(dot(n, h), 0.0, 1.0);
        float denominator = nh * nh * (a2 - 1.0) + 1.0;
        float pdf = a2 / (kPi * denominator * denominator) * 0.25;
        float sampleAngle = 1.0 / (float(count) * max(pdf, 1e-6));
        float lod = clamp(0.5 * log2(sampleAngle / texelAngle) + 1.0, 0.0, uParameters.z - 1.0);
        sum += textureLod(uSourceCube, l, lod) * nl;
        weight += nl;
    }
    return weight > 0.0 ? sum / weight : textureLod(uSourceCube, n, 0.0);
}
vec3 Irradiance(vec3 n)
{
    const uint count = 256u;
    vec3 t, b;
    Basis(n, t, b);
    float lod = max(uParameters.z - 5.0, 0.0);
    vec3 sum = vec3(0.0);
    for(uint i = 0u; i < count; ++i)
    {
        vec2 xi = Hammersley(i, count);
        float phi = 2.0 * kPi * xi.x;
        float cosTheta = sqrt(1.0 - xi.y), sinTheta = sqrt(xi.y);
        vec3 l = t * (sinTheta * cos(phi)) + b * (sinTheta * sin(phi)) + n * cosTheta;
        sum += textureLod(uSourceCube, l, lod).rgb;
    }
    return sum / float(count);
}
float MeanLuminance()
{
    float lod = uParameters.z - 1.0;
    vec3 sum = textureLod(uSourceCube, vec3(1, 0, 0), lod).rgb +
        textureLod(uSourceCube, vec3(-1, 0, 0), lod).rgb +
        textureLod(uSourceCube, vec3(0, 1, 0), lod).rgb +
        textureLod(uSourceCube, vec3(0, -1, 0), lod).rgb +
        textureLod(uSourceCube, vec3(0, 0, 1), lod).rgb +
        textureLod(uSourceCube, vec3(0, 0, -1), lod).rgb;
    return dot(sum / 6.0, vec3(0.2126, 0.7152, 0.0722));
}
void main()
{
    vec3 n = FaceDirection(int(uParameters.x + 0.5), gl_FragCoord.xy / uSizes.x);
    if(uParameters.w > 0.5)
        fragmentColor = vec4(Irradiance(n), MeanLuminance());
    else
        fragmentColor = Specular(n, uParameters.y);
}
