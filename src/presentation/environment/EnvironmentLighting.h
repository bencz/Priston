#pragma once

#include <algorithm>
#include <cmath>
#include "game/world/GameTime.h"
#include "render/scene/RenderMesh.h"

namespace Priston::Presentation
{
// Time keys consume the shared server/gameplay schedule. Dawn starts at 04:00,
// glow at 22:00 and night at 23:00. This policy has no advancing clock.
// These are bounded multipliers in the existing asset color domain, not HDR
// radiance or an attempt to relight pre-baked textures physically.
struct EnvironmentLightKey
{
    float minute;
    float ambient[3];
    float sunColor[3];
    float sunStrength;
};

inline constexpr EnvironmentLightKey kEnvironmentLightKeys[] = {
    // Ambient RGB is the authored palette. Sun RGB retains its color ratios,
    // normalized by its largest component; sunStrength owns direct intensity.
    // Palette phases are mapped onto this game's schedule, not external times.
    {   0, {0.10f, 0.12f, 0.20f}, {1.00f, 0.82f / 1.20f, 0.52f / 1.20f}, 0.00f},
    {Game::World::kDawnMinute, {0.12f, 0.13f, 0.22f}, {1.00f, 0.82f / 1.20f, 0.52f / 1.20f}, 0.00f},
    // Ten game minutes (8 seconds at the server rate), alongside the sky's
    // dawn fade, not an additional game hour of bright sky without direct sun.
    {Game::World::kDawnMinute + 10, {0.40f, 0.35f, 0.34f}, {1.00f, 0.82f / 1.20f, 0.52f / 1.20f}, 0.34f},
    { 300, {0.40f, 0.35f, 0.34f}, {1.00f, 0.82f / 1.20f, 0.52f / 1.20f}, 0.34f},
    { 420, {0.58f, 0.57f, 0.58f}, {1.00f, 1.00f / 1.10f, 0.82f / 1.10f}, 0.36f},
    { 720, {0.64f, 0.65f, 0.68f}, {1.00f, 0.97f, 0.86f}, 0.34f},
    {1020, {0.58f, 0.56f, 0.56f}, {1.00f, 0.99f / 1.12f, 0.80f / 1.12f}, 0.34f},
    {Game::World::kGlowMinute, {0.40f, 0.33f, 0.32f}, {1.00f, 0.72f / 1.25f, 0.42f / 1.25f}, 0.32f},
    // Fade the warm sun to zero without introducing a second (moon) source.
    {Game::World::kDarknessMinute, {0.16f, 0.16f, 0.24f}, {1.00f, 0.72f / 1.25f, 0.42f / 1.25f}, 0.00f},
    {1440, {0.10f, 0.12f, 0.20f}, {1.00f, 0.82f / 1.20f, 0.52f / 1.20f}, 0.00f}
};

inline void ResolveEnvironmentSunDirection(float gameMinutes, float direction[3])
{
    if(!direction) return;
    const float minute = Game::World::WrapTimeOfDay(gameMinutes);
    // Preserve noon at 12:00 without assuming equal morning/evening lengths.
    // The server's day lasts from 04:00 until 23:00, not until 20:00.
    constexpr float noon = 12 * 60;
    const float phase = minute <= noon
        ? 0.5f * std::clamp((minute - Game::World::kDawnMinute) /
            (noon - Game::World::kDawnMinute), 0.0f, 1.0f)
        : 0.5f + 0.5f * std::clamp((minute - noon) /
            (Game::World::kDarknessMinute - noon), 0.0f, 1.0f);
    constexpr float pi = 3.14159265358979323846f;
    direction[0] = std::cos(phase * pi);
    direction[1] = std::sin(phase * pi);
    direction[2] = 0.35f;
    const float inverseLength = 1.0f / std::sqrt(1.0f + 0.35f * 0.35f);
    for(int axis = 0; axis < 3; ++axis) direction[axis] *= inverseLength;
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
    const float transmission = (1.0f - 0.75f * cloudCover) * (1.0f - 0.68f * rainCover);
    const float daylight = std::clamp(1.0f - static_cast<float>(darkness) / 220.0f, 0.0f, 1.0f);
    const float strength = blend(left->sunStrength, right->sunStrength) * transmission * daylight;
    constexpr float overcastTint[3] = {0.96f, 0.98f, 1.00f};
    for(int channel = 0; channel < 3; ++channel)
    {
        result.ambient[channel] = blend(left->ambient[channel], right->ambient[channel]) *
            (1.0f + (overcastTint[channel] - 1.0f) * cloudCover) * (1.0f - 0.06f * rainCover);
        // Clouds suppress the warm direct component while retaining diffuse sky.
        result.sunlight[channel] = blend(left->sunColor[channel], right->sunColor[channel]) * strength;
    }
    result.enabled = true;
    ResolveEnvironmentSunDirection(minute, result.toSun);
    return result;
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
