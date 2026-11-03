#pragma once

#include <algorithm>
#include <cmath>
#include <iterator>

#include "game/world/GameTime.h"
#include "render/shared/Photometry.h"

namespace Priston::Presentation
{
// Photometric light of an outdoor hour (Etervale's PristonPhotometry and
// PristonDayNightCycle): the sun by day and the moon at night at normal
// incidence and the sky's diffuse light on a horizontal surface, in lux per
// channel, and the camera exposure that shows them. The sun follows the
// server's day (dawn at 04:00, sunset at 23:00); its position along that arc
// selects the colour keys Etervale authored for its own 05:30 to 18:45 day.
namespace Photometry
{
using namespace Render::Photometry;

// Etervale's day: sunrise and sunset hours of its colour keys.
inline constexpr float kKeySunrise = 5.5f;
inline constexpr float kKeySunset = 18.75f;

// Etervale's day/night colour keys: the sun's and the sky ambient's tints at
// an hour of its day.
struct ColorKey
{
    float hour;
    float sun[3];
    float ambient[3];
};
inline constexpr ColorKey kColorKeys[] = {
    { 0.0f, {0.30f, 0.34f, 0.46f}, {0.13f, 0.15f, 0.20f}},
    { 5.0f, {0.30f, 0.34f, 0.46f}, {0.13f, 0.15f, 0.20f}},
    { 6.5f, {0.85f, 0.55f, 0.34f}, {0.16f, 0.14f, 0.14f}},
    { 9.0f, {1.00f, 0.96f, 0.86f}, {0.30f, 0.30f, 0.30f}},
    {12.0f, {1.05f, 1.02f, 0.95f}, {0.36f, 0.36f, 0.37f}},
    {15.0f, {1.00f, 0.95f, 0.82f}, {0.32f, 0.31f, 0.30f}},
    {17.5f, {0.92f, 0.52f, 0.28f}, {0.16f, 0.13f, 0.12f}},
    {19.0f, {0.42f, 0.40f, 0.48f}, {0.13f, 0.14f, 0.18f}},
    {20.5f, {0.30f, 0.34f, 0.46f}, {0.13f, 0.15f, 0.20f}},
    {24.0f, {0.30f, 0.34f, 0.46f}, {0.13f, 0.15f, 0.20f}},
};

// Etervale's hour for a server minute: the same position along the day's arc
// (sunrise to sunset) or the night's.
inline float KeyHour(float gameMinutes)
{
    const float minute = Game::World::WrapTimeOfDay(gameMinutes);
    const float dawn = static_cast<float>(Game::World::kDawnMinute);
    const float dusk = static_cast<float>(Game::World::kDarknessMinute);
    if(minute >= dawn && minute < dusk)
        return kKeySunrise + (minute - dawn) / (dusk - dawn) * (kKeySunset - kKeySunrise);
    const float night = minute < dawn ? minute + 1440.0f : minute;
    const float hour = kKeySunset + (night - dusk) / (1440.0f - dusk + dawn) * (24.0f - kKeySunset + kKeySunrise);
    return hour >= 24.0f ? hour - 24.0f : hour;
}

inline void SampleColorKeys(float hour, float sun[3], float ambient[3])
{
    const ColorKey *a = kColorKeys, *b = kColorKeys + 1;
    while(b + 1 < std::end(kColorKeys) && hour > b->hour) { ++a; ++b; }
    const float t = std::clamp((hour - a->hour) / std::max(b->hour - a->hour, 1e-6f), 0.0f, 1.0f);
    for(int i = 0; i < 3; ++i)
    {
        sun[i] = a->sun[i] + (b->sun[i] - a->sun[i]) * t;
        ambient[i] = a->ambient[i] + (b->ambient[i] - a->ambient[i]) * t;
    }
}
} // namespace Photometry

// The light of an outdoor frame: illuminance in lux per channel and the
// exposure that shows it.
struct PhotometricDaylight
{
    // The dominant light (the sun, or the moon when it outshines the sun) at
    // normal incidence, and the sky's light on a horizontal surface.
    float directIlluminance[3]{};
    float skyIlluminance[3]{};
    float horizontalIlluminance = 0.0f;
    float ev100 = 0.0f;
    // Pre-exposed radiance per lux: (pi * 0.4 / 2^EV100) times the
    // compensation, over pi (a white Lambertian surface's radiance E / pi). A
    // white surface under the metered light shows 2^compensation.
    float radiancePerLux = 0.0f;
    bool moon = false;
};

// sunElevation: the sun's true elevation in radians (negative below the
// horizon); incidence: the vertical component of the unit direction the
// dominant light shades from, which meters its share of the horizontal light;
// cloudCover and rainCover: the weather blends (0..1); sunBreak: a break in
// the clouds passing the sun (0..1).
inline PhotometricDaylight ResolvePhotometricDaylight(float gameMinutes, float sunElevation, float incidence,
    float cloudCover, float rainCover, float sunBreak = 0.0f)
{
    using namespace Photometry;
    PhotometricDaylight result;
    cloudCover = std::isfinite(cloudCover) ? std::clamp(cloudCover, 0.0f, 1.0f) : 0.0f;
    rainCover = std::isfinite(rainCover) ? std::clamp(rainCover, 0.0f, 1.0f) : 0.0f;
    cloudCover = std::max(cloudCover, rainCover);
    const float degrees = sunElevation * kDegrees;
    float sunTint[3], ambientTint[3];
    SampleColorKeys(KeyHour(gameMinutes), sunTint, ambientTint);

    float transmitted[3], sunHue[3];
    const float excess = std::max(AirMass(sunElevation) - 1.0f, 0.0f);
    for(int i = 0; i < 3; ++i) transmitted[i] = sunTint[i] * std::exp(-kSpectralExtinction[i] * excess);
    Hue(transmitted, sunHue);
    float moonHue[3], ambientHue[3], clearHue[3];
    Hue(kMoonlightColor, moonHue);
    Hue(ambientTint, ambientHue);
    Hue(kClearSkyColor, clearHue);
    float sunLevel[3], nightSky[3];
    for(int i = 0; i < 3; ++i)
    {
        sunLevel[i] = LevelToIlluminance(sunTint[i]);
        nightSky[i] = LevelToIlluminance(ambientTint[i]) * kNightLevelScale;
    }
    // The moon rises as the sun sinks from 2 to 8 degrees below the horizon.
    const float moonLux = Luminance(sunLevel) * kNightLevelScale * std::clamp(-(degrees + 2.0f) / 6.0f, 0.0f, 1.0f);

    // Daylight from the blue sky is cooler than the keys' grey ambient: the shade
    // reads blue against the sun; toward the horizon the sky's glow warms it.
    const float daylight = std::clamp((degrees + 4.0f) / 10.0f, 0.0f, 1.0f);
    const float blueShare = kSkylightBlueShare * std::clamp(degrees / 30.0f, 0.0f, 1.0f) * daylight;
    float skyMix[3], skyHue[3];
    for(int i = 0; i < 3; ++i) skyMix[i] = ambientHue[i] + (clearHue[i] - ambientHue[i]) * blueShare;
    Hue(skyMix, skyHue);

    // Clouds and rain: the direct beam passes (1 - 0.75 cloud)(1 - 0.68 rain)
    // and none of it under rain clouds, save a break passing the sun; an
    // overcast sky still diffuses 35% of the clear day's light.
    const float breaking = std::isfinite(sunBreak) ? std::clamp(sunBreak, 0.0f, 1.0f) : 0.0f;
    const float transmission = std::max((1.0f - 0.75f * cloudCover) * (1.0f - 0.68f * rainCover) * (1.0f - rainCover),
        kSunBreakLight * breaking);
    const float sunLux = SunIlluminance(sunElevation);
    const float clearSky = SkyIlluminance(sunElevation);
    const float sky = clearSky * (1.0f - cloudCover) +
        0.35f * cloudCover * (sunLux * std::max(std::sin(sunElevation), 0.0f) + clearSky);
    for(int i = 0; i < 3; ++i)
        result.skyIlluminance[i] = std::max(skyHue[i] * sky, nightSky[i]);
    result.moon = !(sunLux > 0.0f && sunLux >= moonLux);
    for(int i = 0; i < 3; ++i)
        result.directIlluminance[i] = (result.moon ? moonHue[i] * moonLux : sunHue[i] * sunLux) * transmission;
    result.horizontalIlluminance = Luminance(result.directIlluminance) * std::clamp(incidence, 0.0f, 1.0f) +
        Luminance(result.skyIlluminance);
    result.ev100 = Ev100FromIlluminance(result.horizontalIlluminance);
    result.radiancePerLux = ExposureAt(result.ev100) * std::exp2(CompensationStops(result.ev100)) / kPi;
    return result;
}
} // namespace Priston::Presentation
