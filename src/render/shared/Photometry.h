#pragma once

#include <algorithm>
#include <cmath>

namespace Priston::Render::Photometry
{
// Photometric light (Etervale's PristonPhotometry): daylight in lux, the
// authored levels it maps, the lamps' falloff and the camera exposure that
// shows them. The day cycle that feeds it lives in
// presentation/environment/PhotometricDaylight.h.
inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kDegrees = 57.29577951308232f;
// Clear-sky solar illuminance before the air's attenuation and the broadband
// extinction per air mass of a slightly hazy sky (Linke turbidity about 3).
inline constexpr float kSolarIlluminance = 120000.0f;
inline constexpr float kSolarExtinction = 0.25f;
// Diffuse daylight on a horizontal surface: kTwilightSky at the horizon plus
// kDaySky * sin(elevation)^0.8, falling by e every kTwilightFalloff degrees below.
inline constexpr float kDaySkyIlluminance = 20000.0f;
inline constexpr float kTwilightSkyIlluminance = 1200.0f;
inline constexpr float kTwilightFalloffDegrees = 1.6f;
// The game's night is lit for play: authored night levels and lamp colours are
// taken as light levels of kNightReference lux each, mapped by kLevelExponent
// (they were authored for a renderer that multiplied the sRGB texel by them).
inline constexpr float kNightReferenceIlluminance = 10.0f;
inline constexpr float kLevelExponent = 1.4f;
// The night's moon and sky against the lamps: dimmer than their authored levels.
inline constexpr float kNightLevelScale = 0.5f;
// Stage lamps: kLampLevelScale times their level's illuminance at
// kLampReferenceDistance world units, by the inverse square of the distance,
// held inside kLampMinimumDistance (the lamp's own size). Effect lights (spells,
// hits) keep their radial falloff and kEffectDaylightShare of the horizontal
// daylight, so they still read at noon.
inline constexpr float kLampLevelScale = 2.0f;
inline constexpr float kLampReferenceDistance = 150.0f;
inline constexpr float kLampMinimumDistance = 45.0f;
inline constexpr float kEffectDaylightShare = 0.12f;
// A break in the clouds passing the sun (WeatherPresentation::SunBreak) lets
// through at least this share of the direct beam; a full lightning flash adds
// this share of the horizontal illuminance as cold sky light, which the
// exposure does not follow: a storm's light doubles at its peak (Etervale's
// weather light).
inline constexpr float kSunBreakLight = 0.7f;
inline constexpr float kFlashShare = 1.0f;
inline constexpr float kFlashColor[3] = {0.82f, 0.88f, 1.0f};
// Reflectance of the ground that lights downward-facing surfaces.
inline constexpr float kGroundAlbedo = 0.2f;
// Incident-meter calibration (ISO 2720, C = 250) and the exposure range.
inline constexpr float kIncidentCalibration = 250.0f;
inline constexpr float kMinimumEv100 = -4.0f;
inline constexpr float kMaximumEv100 = 17.0f;
// Displayed exposure relative to the incident reading: a day key half a stop
// above the meter (the original textures are dark) and below kDimStartEv a
// darkening toward kMaxDimStops, so a low sun reads as evening and the night
// stays dark instead of adapting to the day's level.
inline constexpr float kDayKeyStops = 0.5f;
inline constexpr float kDimStartEv = 15.0f;
inline constexpr float kDimScaleEv = 6.0f;
inline constexpr float kMaxDimStops = 1.9f;
// The sky's share of clear blue light at a high sun, and the moon's hue.
inline constexpr float kSkylightBlueShare = 0.6f;
inline constexpr float kClearSkyColor[3] = {0.78f, 0.9f, 1.2f};
inline constexpr float kMoonlightColor[3] = {1.0f, 0.96f, 0.9f};
// Spectral extinction per air mass at the sRGB primaries: a low sun turns orange.
inline constexpr float kSpectralExtinction[3] = {0.04f, 0.09f, 0.2f};
inline float Luminance(const float c[3])
{
    return 0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2];
}

// The colour of a light with unit luminance.
inline void Hue(const float c[3], float out[3])
{
    const float luminance = Luminance(c);
    for(int i = 0; i < 3; ++i)
        out[i] = luminance > 1e-5f ? c[i] / luminance : 1.0f;
}

// A point light's byte colour as the photometric receivers take it, computed once per light instead of per pixel:
// sign(c) |c / 255|^kLevelExponent * 255 per channel (stage_constants.glsl PointLightContribution).
inline void PointLightLevel(const float color[4], float level[4])
{
    for(int i = 0; i < 3; ++i)
        level[i] = std::copysign(std::pow(std::fabs(color[i]) / 255.0f, kLevelExponent) * 255.0f, color[i]);
    level[3] = 0.0f;
}

inline float LevelToIlluminance(float level)
{
    return level <= 0.0f ? 0.0f : std::pow(level, kLevelExponent) * kNightReferenceIlluminance;
}

// Kasten and Young (1989) relative optical air mass.
inline float AirMass(float elevation)
{
    const float e = std::max(elevation, 0.0f);
    return 1.0f / (std::sin(e) + 0.50572f * std::pow(e * kDegrees + 6.07995f, -1.6364f));
}

// Direct sun at normal incidence, lux; it fades over the half degree of the
// disc crossing the horizon.
inline float SunIlluminance(float elevation)
{
    const float horizon = std::clamp(elevation * kDegrees + 0.5f, 0.0f, 1.0f);
    return kSolarIlluminance * std::exp(-kSolarExtinction * AirMass(elevation)) * horizon;
}

inline float SkyIlluminance(float elevation)
{
    const float degrees = elevation * kDegrees;
    if(degrees >= 0.0f)
        return kTwilightSkyIlluminance + kDaySkyIlluminance * std::pow(std::sin(elevation), 0.8f);
    return kTwilightSkyIlluminance * std::exp(degrees / kTwilightFalloffDegrees);
}

inline float Ev100FromIlluminance(float lux)
{
    return std::clamp(std::log2(std::max(lux, 1e-6f) * 100.0f / kIncidentCalibration), kMinimumEv100, kMaximumEv100);
}

// Display scale of a scene luminance at an EV100: pi * 0.4 / 2^EV100.
inline float ExposureAt(float ev100)
{
    return kPi * 0.4f / std::exp2(ev100);
}

inline float CompensationStops(float ev100)
{
    if(ev100 >= kDimStartEv)
        return kDayKeyStops;
    return kDayKeyStops - kMaxDimStops * (1.0f - std::exp(-(kDimStartEv - ev100) / kDimScaleEv));
}
} // namespace Priston::Render::Photometry
