#pragma once

#include <cmath>

#include "presentation/environment/StageLighting.h"

namespace Priston::Presentation
{
// Photometric lamps (GLB lamps in candela) meet the world through a camera
// exposure. A classic player is 50 units tall, about 1.75 m: one world unit is
// 3.5 cm.
inline constexpr float kWorldMetersPerUnit = 0.035f;
// Interiors keep the classic display-referred light: EV100 of a sunny day by
// day and of the lamp-lit night by night. The night value follows the classic
// night lamp curve, so photometric lamps reach their full brightness exactly
// when classic night lamps do.
inline constexpr float kDaylightEv100 = 15.0f;
inline constexpr float kNightEv100 = 4.0f;

inline float PhotometricExposureEv100(int darkness, float dayEv100)
{
    const float night = NightLampIntensity(darkness, 0.0f) / NightLampIntensity(1 << 16, 0.0f);
    return dayEv100 + (kNightEv100 - dayEv100) * night;
}

// Scene light per cd/m^2 of an interior: H = 1 / (1.2 * 2^EV100) (the
// saturation-based sensor model of ISO 12232 with K = 12.5, q = 0.65).
// Outdoors the photometric daylight's exposure applies
// (EnvironmentLightingFrame::exposure).
inline float PhotometricExposure(float ev100)
{
    return 1.0f / (1.2f * std::exp2(ev100));
}

// Byte light times squared world units per candela at an exposure (scene light
// per cd/m^2). A lamp of intensity I at d units gives illuminance
// E = I / (d * kWorldMetersPerUnit)^2 lux; a white diffuse surface shows
// E * exposure / pi, 255 in bytes.
inline float PhotometricLampScale(float exposure)
{
    constexpr float pi = 3.14159265358979323846f;
    return 255.0f * exposure / (pi * kWorldMetersPerUnit * kWorldMetersPerUnit);
}

// The exposure of the frame being presented, published by the world view.
inline float &CurrentSceneExposure()
{
    static float exposure = PhotometricExposure(kDaylightEv100);
    return exposure;
}
} // namespace Priston::Presentation
