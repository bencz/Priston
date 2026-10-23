#include "render/shared/EnvironmentProbe.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace Priston::Render
{
namespace
{
struct Vector
{
    float x, y, z;
};

Vector Cross(const Vector &a, const Vector &b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

float Dot(const Vector &a, const Vector &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

constexpr Vector kFaceLook[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
constexpr Vector kFaceUp[6] = {{0, 1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {0, 1, 0}, {0, 1, 0}};

float RadicalInverse(std::uint32_t bits)
{
    bits = (bits << 16u) | (bits >> 16u);
    bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
    bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
    bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
    bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
    return static_cast<float>(bits) * 2.3283064365386963e-10f;
}
} // namespace

void BuildCubeFaceViewProjection(const float eye[3], unsigned face, float farPlane, float out[16])
{
    const Vector z = kFaceLook[face % 6];
    const Vector x = Cross(kFaceUp[face % 6], z);
    const Vector y = Cross(z, x);
    const Vector position{eye[0], eye[1], eye[2]};
    const float view[16] = {
        x.x, y.x, z.x, 0.0f,
        x.y, y.y, z.y, 0.0f,
        x.z, y.z, z.z, 0.0f,
        -Dot(x, position), -Dot(y, position), -Dot(z, position), 1.0f};
    const float depthScale = farPlane / (farPlane - kEnvironmentNearPlane);
    const float projection[16] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, depthScale, 1.0f,
        0.0f, 0.0f, -kEnvironmentNearPlane * depthScale, 0.0f};
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
        {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k)
                sum += view[row * 4 + k] * projection[k * 4 + column];
            out[row * 4 + column] = sum;
        }
}

void CubeFaceDirection(unsigned face, float s, float t, float direction[3])
{
    const float u = 2.0f * s - 1.0f, v = 2.0f * t - 1.0f;
    Vector result{};
    switch (face % 6)
    {
    case 0: result = {1.0f, -v, -u}; break;
    case 1: result = {-1.0f, -v, u}; break;
    case 2: result = {u, 1.0f, v}; break;
    case 3: result = {u, -1.0f, -v}; break;
    case 4: result = {u, -v, 1.0f}; break;
    default: result = {-u, -v, -1.0f}; break;
    }
    const float inverseLength = 1.0f / std::sqrt(Dot(result, result));
    direction[0] = result.x * inverseLength;
    direction[1] = result.y * inverseLength;
    direction[2] = result.z * inverseLength;
}

std::uint16_t FloatToHalf(float value)
{
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    const std::uint32_t sign = (bits >> 16) & 0x8000u;
    const std::uint32_t magnitude = bits & 0x7fffffffu;
    if (magnitude >= 0x7f800000u)
        return static_cast<std::uint16_t>(sign | 0x7c00u | (magnitude > 0x7f800000u ? 0x200u : 0u));
    if (magnitude >= 0x477ff000u)
        return static_cast<std::uint16_t>(sign | 0x7c00u);
    if (magnitude < 0x38800000u)
    {
        // Subnormal half: round the shifted mantissa to nearest even.
        if (magnitude < 0x33000000u) return static_cast<std::uint16_t>(sign);
        const std::uint32_t exponent = magnitude >> 23;
        const std::uint32_t mantissa = (magnitude & 0x7fffffu) | 0x800000u;
        const std::uint32_t shift = 126u - exponent;
        std::uint32_t half = mantissa >> shift;
        const std::uint32_t remainder = mantissa & ((1u << shift) - 1u);
        const std::uint32_t midpoint = 1u << (shift - 1u);
        if (remainder > midpoint || (remainder == midpoint && (half & 1u))) ++half;
        return static_cast<std::uint16_t>(sign | half);
    }
    std::uint32_t half = ((magnitude - 0x38000000u) >> 13);
    const std::uint32_t remainder = magnitude & 0x1fffu;
    if (remainder > 0x1000u || (remainder == 0x1000u && (half & 1u))) ++half;
    return static_cast<std::uint16_t>(sign | half);
}

namespace
{
// Estevez and Kulla's fitted shadowing of the Charlie sheen distribution
// (as the glTF sample viewer evaluates it), at alpha = roughness^2.
float SheenLambdaHelper(float x, float alpha)
{
    const float t = (1.0f - alpha) * (1.0f - alpha);
    const auto mix = [t](float a, float b) { return a + (b - a) * t; };
    return mix(21.5473f, 25.3245f) / (1.0f + mix(3.82987f, 3.32435f) * std::pow(x, mix(0.19823f, 0.16801f))) +
        mix(-1.97760f, -1.27393f) * x + mix(-4.32054f, -4.85967f);
}
float SheenLambda(float cosine, float alpha)
{
    return cosine < 0.5f ? std::exp(SheenLambdaHelper(cosine, alpha)) :
        std::exp(2.0f * SheenLambdaHelper(0.5f, alpha) - SheenLambdaHelper(1.0f - cosine, alpha));
}
}

float SheenVisibility(float nl, float nv, float alpha)
{
    if (nl <= 0.0f || nv <= 0.0f) return 0.0f;
    return std::clamp(1.0f / ((1.0f + SheenLambda(nv, alpha) + SheenLambda(nl, alpha)) * 4.0f * nv * nl), 0.0f, 1.0f);
}

std::vector<std::uint16_t> BuildEnvironmentBrdf(int size, unsigned samples)
{
    std::vector<std::uint16_t> table(static_cast<std::size_t>(std::max(size, 0)) * std::max(size, 0) * 4);
    constexpr float pi = 3.14159265358979323846f;
    for (int row = 0; row < size; ++row)
    {
        const float roughness = (row + 0.5f) / size;
        const float alpha = roughness * roughness, alpha2 = alpha * alpha;
        for (int column = 0; column < size; ++column)
        {
            const float nv = (column + 0.5f) / size;
            const Vector view{std::sqrt(1.0f - nv * nv), 0.0f, nv};
            double scale = 0.0, bias = 0.0;
            for (unsigned sample = 0; sample < samples; ++sample)
            {
                const float u = (sample + 0.5f) / samples, w = RadicalInverse(sample);
                const float phi = 2.0f * pi * u;
                const float cosTheta = std::sqrt((1.0f - w) / (1.0f + (alpha2 - 1.0f) * w));
                const float sinTheta = std::sqrt(std::max(0.0f, 1.0f - cosTheta * cosTheta));
                const Vector half{sinTheta * std::cos(phi), sinTheta * std::sin(phi), cosTheta};
                const float vh = Dot(view, half);
                const Vector light{2.0f * vh * half.x - view.x, 2.0f * vh * half.y - view.y, 2.0f * vh * half.z - view.z};
                const float nl = std::clamp(light.z, 0.0f, 1.0f);
                if (nl <= 0.0f) continue;
                const float nh = std::clamp(half.z, 0.0f, 1.0f), clampedVh = std::clamp(vh, 0.0f, 1.0f);
                const float visibility = 0.5f / std::max(nv * std::sqrt(nl * nl * (1.0f - alpha2) + alpha2) +
                    nl * std::sqrt(nv * nv * (1.0f - alpha2) + alpha2), 1e-5f);
                // D * V * F * NdotL / pdf with pdf = D * NdotH / (4 * VdotH).
                const float weight = visibility * 4.0f * clampedVh * nl / std::max(nh, 1e-5f);
                const float fresnel = std::pow(1.0f - clampedVh, 5.0f);
                scale += (1.0f - fresnel) * weight;
                bias += fresnel * weight;
            }
            // Sheen: cosine-weighted light directions, so that each sample
            // weighs pi * D * V.
            const float sheenAlpha = std::max(alpha, 1e-3f);
            double sheen = 0.0;
            for (unsigned sample = 0; sample < samples; ++sample)
            {
                const float u = (sample + 0.5f) / samples, w = RadicalInverse(sample);
                const float phi = 2.0f * pi * u;
                const float sinLight = std::sqrt(w);
                const Vector light{sinLight * std::cos(phi), sinLight * std::sin(phi), std::sqrt(1.0f - w)};
                const float nl = light.z;
                if (nl <= 0.0f) continue;
                Vector half{view.x + light.x, view.y + light.y, view.z + light.z};
                const float length = std::sqrt(Dot(half, half));
                if (length <= 1e-6f) continue;
                const float nh = half.z / length;
                const float sinHalf = std::sqrt(std::max(0.0f, 1.0f - nh * nh));
                const float distribution = (2.0f + 1.0f / sheenAlpha) * std::pow(sinHalf, 1.0f / sheenAlpha) / (2.0f * pi);
                sheen += pi * distribution * SheenVisibility(nl, nv, sheenAlpha);
            }
            const auto index = (static_cast<std::size_t>(row) * size + column) * 4;
            table[index] = FloatToHalf(static_cast<float>(scale / samples));
            table[index + 1] = FloatToHalf(static_cast<float>(bias / samples));
            // The fitted visibility gains energy at grazing angles below a
            // roughness of about 0.15; the lobe reflects at most what reaches it.
            table[index + 2] = FloatToHalf(static_cast<float>(std::min(sheen / samples, 1.0)));
            table[index + 3] = FloatToHalf(1.0f);
        }
    }
    return table;
}
} // namespace Priston::Render
