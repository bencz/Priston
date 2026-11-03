#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace Priston::Presentation
{
// DarkLevel is the interpolated environment darkness, not the binary game-hour
// switch. Keep lamps and their additive lens sprites on the same smooth curve.
// The shown rain (0..1) lights them too, fully in a downpour (Etervale's lamps
// in the rain).
inline float NightLampIntensity(int darkness, float rain)
{
    const float t = std::clamp((static_cast<float>(darkness) - 24.0f) / 120.0f, 0.0f, 1.0f);
    const float wet = std::isfinite(rain) ? std::clamp(rain, 0.0f, 1.0f) : 0.0f;
    return 0.9f * std::max(t * t * (3.0f - 2.0f * t), wet);
}

inline int NightLampChannel(int channel, int darkness, float rain)
{
    return static_cast<int>(channel * NightLampIntensity(darkness, rain));
}

// Presentation-only lens glow, independent of the lamp's range/light energy.
// ADDCOLOR adds source RGB squared. Taking the square root here makes the
// additive energy follow visibility and twilight linearly instead of squaring
// the fade. The authored texture still supplies its own color and radial shape.
inline constexpr int kLampHaloSize = 56;
inline constexpr int kLampCoreSize = 24;
struct LampGlow
{
    float haloAmplitude = 0;
    float coreAmplitude = 0;
};
inline LampGlow ResolveLampGlow(float visibility, float intensity)
{
    if(!std::isfinite(visibility) || !std::isfinite(intensity)) return {};
    const float energy = std::clamp(visibility, 0.0f, 1.0f) * std::clamp(intensity, 0.0f, 1.0f);
    // Keep a legible emitter distinct from its weak peripheral halo. The
    // shipped radial texture is also squared by ADDCOLOR, reducing its peak.
    return {std::sqrt(0.18f * energy), std::sqrt(0.60f * energy)};
}

inline std::array<float, 3> LampGlowTint(int red, int green, int blue)
{
    const int maximum = std::max({red, green, blue, 0});
    if(maximum == 0) return {1, 1, 1}; // LENS-only entries may have no light RGB.
    return {std::sqrt(float(std::max(red, 0)) / maximum),
        std::sqrt(float(std::max(green, 0)) / maximum),
        std::sqrt(float(std::max(blue, 0)) / maximum)};
}
}
