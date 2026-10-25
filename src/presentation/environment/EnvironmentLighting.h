#pragma once

#include <algorithm>
#include <cmath>
#include "game/world/GameTime.h"
#include "presentation/environment/DaylightModel.h"
#include "render/scene/RenderMesh.h"
#include "render/shared/Atmosphere.h"

namespace Priston::Presentation
{
// Time keys consume the shared server/gameplay schedule. Dawn starts at 04:00,
// glow at 22:00 and night at 23:00. This policy has no advancing clock.
// These are bounded multipliers in the existing asset color domain, not HDR
// radiance or an attempt to relight pre-baked textures physically. By day the
// keys set the level of a horizontal surface and DaylightModel divides it.
struct EnvironmentLightKey
{
    float minute;
    float ambient[3];
    float sunColor[3];
    float sunStrength;
};

inline constexpr EnvironmentLightKey kEnvironmentLightKeys[] = {
    {   0, {0.64f, 0.68f, 0.76f}, {1.00f, 0.84f, 0.58f}, 0.00f},
    {Game::World::kDawnMinute, {0.64f, 0.68f, 0.76f}, {1.00f, 0.84f, 0.58f}, 0.00f},
    // Ten game minutes (8 seconds at the server rate), alongside the sky's
    // dawn fade, not an additional game hour of bright sky without direct sun.
    {Game::World::kDawnMinute + 10, {0.70f, 0.68f, 0.65f}, {1.00f, 0.86f, 0.62f}, 0.34f},
    { 300, {0.70f, 0.68f, 0.65f}, {1.00f, 0.86f, 0.62f}, 0.34f},
    { 420, {0.68f, 0.71f, 0.77f}, {1.00f, 0.94f, 0.82f}, 0.36f},
    { 720, {0.68f, 0.71f, 0.76f}, {1.00f, 0.97f, 0.90f}, 0.34f},
    {1020, {0.68f, 0.71f, 0.76f}, {1.00f, 0.97f, 0.90f}, 0.34f},
    {Game::World::kGlowMinute, {0.66f, 0.68f, 0.76f}, {1.00f, 0.59f, 0.31f}, 0.32f},
    {Game::World::kDarknessMinute, {0.64f, 0.68f, 0.76f}, {1.00f, 0.59f, 0.31f}, 0.00f},
    {1440, {0.64f, 0.68f, 0.76f}, {1.00f, 0.84f, 0.58f}, 0.00f}
};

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

// Elevation of the sun above the horizon in radians; zero by night. Its light
// follows the full arc even where the shadow direction stops descending.
inline float SolarElevation(float gameMinutes)
{
    if(Game::World::SkyPeriod(Game::World::WrapTimeOfDay(gameMinutes)) == 2) return 0.0f;
    float arc[3];
    ResolveEnvironmentArc(gameMinutes, arc);
    return std::asin(std::clamp(arc[1], 0.0f, 1.0f));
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

// Largest ambient plus sunlight of a channel by day.
inline constexpr float kMaxEnvironmentLight = 1.25f;

// Twilight: the classic level holds while the sun is above kTwilightElevation
// and falls to kTwilightLevel of it at the horizon, so the world darkens with
// the sky before the night's darkness takes over.
inline constexpr float kTwilightElevation = 0.26f;
inline constexpr float kTwilightLevel = 0.5f;
// Darkness of the standard glow and night skies: between them the night's
// darkness offset replaces the twilight dimming.
inline constexpr float kTwilightGlowDarkness = 30.0f;
inline constexpr float kTwilightNightDarkness = 145.0f;

inline float TwilightLevel(float elevation, int darkness)
{
    float day = std::clamp(elevation / kTwilightElevation, 0.0f, 1.0f);
    day = day * day * (3.0f - 2.0f * day);
    float night = std::clamp((static_cast<float>(darkness) - kTwilightGlowDarkness) /
        (kTwilightNightDarkness - kTwilightGlowDarkness), 0.0f, 1.0f);
    night = night * night * (3.0f - 2.0f * night);
    const float level = kTwilightLevel + (1.0f - kTwilightLevel) * day;
    return level + (1.0f - level) * night;
}

// Share of the direct beam that clouds and rain let through.
inline float WeatherTransmission(float cloudCover, float rainCover)
{
    return (1.0f - 0.75f * cloudCover) * (1.0f - 0.68f * rainCover);
}

// The direct beam of the daylight balance: rain clouds leave none.
inline float DaylightTransmission(float cloudCover, float rainCover)
{
    return WeatherTransmission(cloudCover, rainCover) * (1.0f - rainCover);
}

inline Render::EnvironmentLightingFrame ResolveEnvironmentLighting(
    float gameMinutes, float cloudCover, float rainCover, int darkness)
{
    Render::EnvironmentLightingFrame result;
    if(!std::isfinite(gameMinutes)) return result;
    const float minute = Game::World::WrapTimeOfDay(gameMinutes);
    cloudCover = std::isfinite(cloudCover) ? std::clamp(cloudCover, 0.0f, 1.0f) : 0.0f;
    rainCover = std::isfinite(rainCover) ? std::clamp(rainCover, 0.0f, 1.0f) : 0.0f;
    cloudCover = std::max(cloudCover, rainCover);
    const EnvironmentLightKey* left = kEnvironmentLightKeys;
    const EnvironmentLightKey* right = left + 1;
    while(minute > right->minute) { ++left; ++right; }
    float t = (minute - left->minute) / (right->minute - left->minute);
    t = t * t * (3.0f - 2.0f * t);
    const auto blend = [t](float a, float b) { return a + (b - a) * t; };
    const float transmission = WeatherTransmission(cloudCover, rainCover);
    const float daylight = std::clamp(1.0f - static_cast<float>(darkness) / 220.0f, 0.0f, 1.0f);
    const float strength = blend(left->sunStrength, right->sunStrength) * transmission * daylight;
    float moonStrength = 0.0f;
    if(Game::World::SkyPeriod(minute) == 2)
    {
        const float nightMinute = minute < Game::World::kDawnMinute ? minute + 1440 : minute;
        // Smooth ten-minute handoffs while sunlight is zero. Moonlight divides
        // the existing night sky budget; it does not brighten the whole map.
        float moonFade = std::clamp(std::min(nightMinute - Game::World::kDarknessMinute,
            1440 + Game::World::kDawnMinute - nightMinute) / 10.0f, 0.0f, 1.0f);
        moonFade = moonFade * moonFade * (3.0f - 2.0f * moonFade);
        moonStrength = 0.18f * moonFade * transmission *
            std::clamp((220.0f - darkness) / 75.0f, 0.0f, 1.0f);
    }
    constexpr float overcastTint[3] = {0.96f, 0.98f, 1.00f};
    constexpr float moonColor[3] = {0.65f, 0.78f, 1.00f};
    for(int channel = 0; channel < 3; ++channel)
    {
        result.ambient[channel] = blend(left->ambient[channel], right->ambient[channel]) *
            (1.0f + (overcastTint[channel] - 1.0f) * cloudCover) * (1.0f - 0.06f * rainCover);
        // Clouds suppress the warm direct component while retaining diffuse sky.
        result.sunlight[channel] = blend(left->sunColor[channel], right->sunColor[channel]) * strength;
        // The existing GPU 'sunlight' slot holds the dominant directional light.
        // Return cloud-suppressed moon energy to diffuse sky, never to lamps.
        const float moon = moonColor[channel] * moonStrength;
        result.ambient[channel] -= moon;
        result.sunlight[channel] += moon;
    }
    result.enabled = true;
    result.groundAlbedo = kGroundAlbedo;
    ResolveEnvironmentDirection(minute, result.toSun);
    ResolveSkyLights(minute, result);
    result.skyCloud = cloudCover;
    result.skyRain = rainCover;
    if(Game::World::SkyPeriod(minute) != 2)
    {
        // The keys give the classic brightness of a horizontal surface, dimmed
        // in twilight; the daylight model divides it between sun and sky and
        // colours both.
        const auto balance = ResolveDaylight(SolarElevation(minute), result.toSun[1],
            DaylightTransmission(cloudCover, rainCover), cloudCover);
        const float level = (DaylightLuminance(result.ambient) + DaylightLuminance(result.sunlight) * result.toSun[1]) *
            TwilightLevel(SolarElevation(minute), darkness);
        float sky[3], sunHue[3];
        for(int channel = 0; channel < 3; ++channel)
        {
            sky[channel] = result.ambient[channel] * balance.skyTint[channel];
            sunHue[channel] = balance.sunHue[channel] / result.toSun[1];
        }
        const float skyLuminance = std::max(DaylightLuminance(sky), 1e-6f);
        // A low sun lights the surfaces facing it far more than the ground, and
        // the classic colour domain clips such light: the share is kept where
        // no channel of ambient plus sunlight exceeds kMaxEnvironmentLight.
        float lowest = 0.0f, highest = 1.0f;
        for(int channel = 0; channel < 3; ++channel)
        {
            const float slope = level * (sunHue[channel] - sky[channel] / skyLuminance);
            const float room = kMaxEnvironmentLight - level * sky[channel] / skyLuminance;
            if(slope > 1e-6f) highest = std::min(highest, room / slope);
            else if(slope < -1e-6f) lowest = std::max(lowest, room / slope);
        }
        const float share = std::clamp(balance.directShare * daylight, lowest, std::max(highest, lowest));
        for(int channel = 0; channel < 3; ++channel)
        {
            result.ambient[channel] = level * (1.0f - share) * sky[channel] / skyLuminance;
            result.sunlight[channel] = level * share * sunHue[channel];
        }
    }
    else
    {
        const float twilight = TwilightLevel(0.0f, darkness);
        for(int channel = 0; channel < 3; ++channel)
        {
            result.ambient[channel] *= twilight;
            result.sunlight[channel] *= twilight;
        }
    }
    return result;
}

// Opacity of the dominant light's shadow. Receivers scale authored light by
// ambient + sunlight * visibility, so a full shadow darkens a surface by the
// sunlight share. Below about 4.5% that change is not perceptible and no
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
