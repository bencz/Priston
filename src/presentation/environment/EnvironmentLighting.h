#pragma once

#include <algorithm>
#include <cmath>
#include "game/world/GameTime.h"
#include "presentation/environment/PhotometricDaylight.h"
#include "render/scene/RenderMesh.h"
#include "render/shared/Atmosphere.h"

namespace Priston::Presentation
{
// The sun's (by night the moon's) arc, unit length, before the minimum
// elevation that keeps shadows short.
inline void ResolveEnvironmentArc(float gameMinutes, float direction[3])
{
    const float minute = Game::World::WrapTimeOfDay(gameMinutes);
    // Preserve noon at 12:00 without assuming equal morning/evening lengths.
    // The server's day lasts from 04:00 until 23:00, not until 20:00.
    constexpr float noon = 12 * 60;
    const bool night = Game::World::SkyPeriod(minute) == 2;
    const float nightMinute = minute < Game::World::kDawnMinute ? minute + 1440 : minute;
    const float nightDuration = 1440 + Game::World::kDawnMinute - Game::World::kDarknessMinute;
    const float phase = night ? (nightMinute - Game::World::kDarknessMinute) / nightDuration : minute <= noon
        ? 0.5f * std::clamp((minute - Game::World::kDawnMinute) /
            (noon - Game::World::kDawnMinute), 0.0f, 1.0f)
        : 0.5f + 0.5f * std::clamp((minute - noon) /
            (Game::World::kDarknessMinute - noon), 0.0f, 1.0f);
    constexpr float pi = 3.14159265358979323846f;
    // One dominant light: sun east-to-west by day, moon west-to-east at night.
    // The endpoints coincide and the night arc crosses midnight continuously.
    direction[0] = (night ? -1.0f : 1.0f) * std::cos(phase * pi);
    direction[1] = std::sin(phase * pi);
    direction[2] = 0.35f;
    const float inverseLength = 1.0f / std::sqrt(1.0f + 0.35f * 0.35f);
    for(int axis = 0; axis < 3; ++axis) direction[axis] *= inverseLength;
}

inline void ResolveEnvironmentDirection(float gameMinutes, float direction[3])
{
    if(!direction) return;
    ResolveEnvironmentArc(gameMinutes, direction);
    constexpr float minimumElevation = 0.42f;
    if(direction[1] < minimumElevation)
    {
        const float scale = std::sqrt((1.0f - minimumElevation * minimumElevation) /
            (direction[0] * direction[0] + direction[2] * direction[2]));
        direction[0] *= scale;
        direction[2] *= scale;
        direction[1] = minimumElevation;
    }
}

// The physical sky's lights: by day the sun along its arc; at night the moon
// along the night arc, faded in and out over ten minutes like its light, while
// the sun continues below the horizon from where it set to where it rises.
inline void ResolveSkyLights(float gameMinutes, Render::EnvironmentLightingFrame &frame)
{
    const float minute = Game::World::WrapTimeOfDay(gameMinutes);
    float arc[3];
    ResolveEnvironmentArc(minute, arc);
    frame.skySunIlluminance = 1.0f;
    frame.skyMoonIlluminance = 0.0f;
    frame.skyTurn = minute / 1440.0f * 6.28318530718f;
    if(Game::World::SkyPeriod(minute) != 2)
    {
        for(int axis = 0; axis < 3; ++axis)
            frame.skyToSun[axis] = arc[axis];
    }
    else
    {
        const float nightMinute = minute < Game::World::kDawnMinute ? minute + 1440 : minute;
        const float nightDuration = 1440 + Game::World::kDawnMinute - Game::World::kDarknessMinute;
        constexpr float pi = 3.14159265358979323846f;
        const float angle = pi * (1.0f + (nightMinute - Game::World::kDarknessMinute) / nightDuration);
        const float inverseLength = 1.0f / std::sqrt(1.0f + 0.35f * 0.35f);
        frame.skyToSun[0] = std::cos(angle) * inverseLength;
        frame.skyToSun[1] = std::sin(angle) * inverseLength;
        frame.skyToSun[2] = 0.35f * inverseLength;
        for(int axis = 0; axis < 3; ++axis)
            frame.skyToMoon[axis] = arc[axis];
        float fade = std::clamp(std::min(nightMinute - Game::World::kDarknessMinute,
            1440 + Game::World::kDawnMinute - nightMinute) / 10.0f, 0.0f, 1.0f);
        frame.skyMoonIlluminance = Render::kMoonSkyIlluminance * fade * fade * (3.0f - 2.0f * fade);
    }
    frame.sky = true;
}

// Outdoor light from the photometric daylight model (PhotometricDaylight):
// ambient (the sky's light on an upward surface) and the dominant light are
// pre-exposed linear radiance of a white Lambertian surface. Shading takes the
// direction of ResolveEnvironmentDirection; the sun's light follows its true
// elevation, so a low sun is weak and red while its shadows stay short.
inline Render::EnvironmentLightingFrame ResolveEnvironmentLighting(float gameMinutes, float cloudCover, float rainCover)
{
    Render::EnvironmentLightingFrame result;
    if(!std::isfinite(gameMinutes)) return result;
    const float minute = Game::World::WrapTimeOfDay(gameMinutes);
    cloudCover = std::isfinite(cloudCover) ? std::clamp(cloudCover, 0.0f, 1.0f) : 0.0f;
    rainCover = std::isfinite(rainCover) ? std::clamp(rainCover, 0.0f, 1.0f) : 0.0f;
    cloudCover = std::max(cloudCover, rainCover);
    ResolveEnvironmentDirection(minute, result.toSun);
    ResolveSkyLights(minute, result);
    const float sunElevation = std::asin(std::clamp(result.skyToSun[1], -1.0f, 1.0f));
    const auto daylight = ResolvePhotometricDaylight(minute, sunElevation, result.toSun[1], cloudCover, rainCover);
    for(int channel = 0; channel < 3; ++channel)
    {
        result.ambient[channel] = daylight.skyIlluminance[channel] * daylight.radiancePerLux;
        result.sunlight[channel] = daylight.directIlluminance[channel] * daylight.radiancePerLux;
    }
    using namespace Photometry;
    result.lampRadiance = kNightReferenceIlluminance * kLampLevelScale * daylight.radiancePerLux;
    result.effectRadiance = std::max(kNightReferenceIlluminance, kEffectDaylightShare * daylight.horizontalIlluminance) *
        daylight.radiancePerLux;
    result.exposure = kPi * daylight.radiancePerLux;
    result.ev100 = daylight.ev100;
    result.enabled = true;
    result.groundAlbedo = kGroundAlbedo;
    result.skyCloud = cloudCover;
    result.skyRain = rainCover;
    return result;
}

// Opacity of the dominant light's shadow. Receivers take ambient + sunlight *
// visibility, so a full shadow darkens a surface by the sunlight share. Below
// about 4.5% that change is not perceptible and no
// cascade is rendered; the fade to 8% keeps weather/time transitions smooth.
inline float DirectionalShadowOpacity(const Render::EnvironmentLightingFrame& frame)
{
    float share = 0.0f;
    for(int channel = 0; channel < 3; ++channel)
    {
        const float lit = frame.ambient[channel] + frame.sunlight[channel];
        if(frame.sunlight[channel] > 0.0f && lit > 0.0f)
            share = std::max(share, frame.sunlight[channel] / lit);
    }
    const float t = std::clamp((share - 0.045f) / (0.08f - 0.045f), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Real-time smoothing is independent of FPS and of the accelerated game clock.
// First sample snaps to current weather (no artificial clear sky after login).
class EnvironmentWeatherBlend
{
public:
    void Update(int weatherMode, bool weatherEnabled, float seconds)
    {
        const float targetCloud = weatherEnabled && (weatherMode == 1 || weatherMode == 2) ? 1.0f : 0.0f;
        const float targetRain = weatherEnabled && weatherMode == 2 ? 1.0f : 0.0f;
        const float amount = initialized_ ?
            1.0f - std::exp(-std::max(std::isfinite(seconds) ? seconds : 0.0f, 0.0f) / 2.0f) : 1.0f;
        cloud_ += (targetCloud - cloud_) * amount;
        rain_ += (targetRain - rain_) * amount;
        initialized_ = true;
    }
    float Cloud() const { return cloud_; }
    float Rain() const { return rain_; }
private:
    float cloud_ = 0.0f, rain_ = 0.0f;
    bool initialized_ = false;
};
}
