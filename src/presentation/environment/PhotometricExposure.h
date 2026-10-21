#pragma once

#include <algorithm>
#include <cmath>

#include "presentation/environment/EnvironmentLighting.h"
#include "presentation/environment/StageLighting.h"

namespace Priston::Presentation
{
// Photometric lamps (GLB lamps in candela) meet the classic display-referred
// world through a camera exposure. A classic player is 50 units tall, about
// 1.75 m: one world unit is 3.5 cm.
inline constexpr float kWorldMetersPerUnit = 0.035f;
// EV100 of interiors (a sunny day's) and of the lamp-lit night. The night value
// follows the classic night lamp curve, so photometric lamps reach their full
// brightness exactly when classic night lamps do.
inline constexpr float kDaylightEv100 = 15.0f;
inline constexpr float kNightEv100 = 4.0f;

// EV100 of outdoor daylight: the exposure at which a white diffuse surface
// under the day's horizontal illuminance (DaylightModel) shows the level the
// environment gives that surface. Photometric lamps keep their physical ratio
// to daylight at every hour, faint at noon and distinct at dusk.
inline float DaylightEv100(float gameMinutes, float cloudCover, float rainCover)
{
    const auto frame = ResolveEnvironmentLighting(gameMinutes, cloudCover, rainCover, 0);
    if(!frame.enabled) return kDaylightEv100;
    cloudCover = std::isfinite(cloudCover) ? std::clamp(cloudCover, 0.0f, 1.0f) : 0.0f;
    rainCover = std::isfinite(rainCover) ? std::clamp(rainCover, 0.0f, 1.0f) : 0.0f;
    const auto balance = ResolveDaylight(SolarElevation(gameMinutes), frame.toSun[1],
        DaylightTransmission(std::max(cloudCover, rainCover), rainCover), std::max(cloudCover, rainCover));
    const float level = DaylightLuminance(frame.ambient) + DaylightLuminance(frame.sunlight) * frame.toSun[1];
    // E * H / pi = level with H = 1 / (1.2 * 2^EV100).
    constexpr float pi = 3.14159265358979323846f;
    return std::log2(balance.horizontal / (1.2f * pi * std::max(level, 1e-3f)));
}

inline float PhotometricExposureEv100(int darkness, float dayEv100)
{
    const float night = NightLampIntensity(darkness) / NightLampIntensity(1 << 16);
    return dayEv100 + (kNightEv100 - dayEv100) * night;
}

// Scene light per luminance: H = 1 / (1.2 * 2^EV100) (the saturation-based
// sensor model of ISO 12232 with K = 12.5, q = 0.65).
inline float PhotometricExposure(float ev100)
{
    return 1.0f / (1.2f * std::exp2(ev100));
}

// Byte light times squared world units per candela. A lamp of intensity I at d
// units gives illuminance E = I / (d * kWorldMetersPerUnit)^2 lux; a white
// diffuse surface's exposed luminance E * H / pi is the classic light
// multiplier, 255 in bytes.
inline float PhotometricLampScale(float ev100)
{
    constexpr float pi = 3.14159265358979323846f;
    return 255.0f * PhotometricExposure(ev100) / (pi * kWorldMetersPerUnit * kWorldMetersPerUnit);
}

// The exposure of the frame being presented, published by the world view.
inline float &CurrentPhotometricEv100()
{
    static float ev100 = kDaylightEv100;
    return ev100;
}
} // namespace Priston::Presentation
