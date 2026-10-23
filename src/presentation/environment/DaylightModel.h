#pragma once

#include <algorithm>
#include <cmath>

#include "render/shared/Atmosphere.h"

namespace Priston::Presentation
{
// Clear-sky daylight by solar elevation (radians above the horizon), in lux.
// A slightly hazy sky (Linke turbidity about 4): the direct beam loses
// kSolarExtinction per air mass, and the diffuse sky on a horizontal surface is
// kTwilightSkyIlluminance at the horizon plus kDaySkyIlluminance * sin(e)^0.8.
inline constexpr float kSolarIlluminance = 120000.0f;
inline constexpr float kSolarExtinction = 0.3f;
inline constexpr float kDaySkyIlluminance = 25000.0f;
inline constexpr float kTwilightSkyIlluminance = 1500.0f;
// Hue of the sun at the zenith and of a clear sky's irradiance; overcast light
// is nearly neutral.
inline constexpr float kZenithSunHue[3] = {1.0f, 0.97f, 0.92f};
inline constexpr float kClearSkyTint[3] = {0.94f, 1.0f, 1.08f};
inline constexpr float kOvercastSkyTint[3] = {0.97f, 0.99f, 1.0f};
// The clear sky's tint grows over the first degrees of elevation; at the
// horizon the sky keeps the colour of the night ambient it continues.
inline constexpr float kSkyTintElevation = 0.26f;
// Share of the clear day's light that an overcast sky still diffuses.
inline constexpr float kOvercastDiffuse = 0.35f;
// Reflectance of the ground that lights downward-facing surfaces.
inline constexpr float kGroundAlbedo = 0.2f;

inline float DaylightLuminance(const float rgb[3])
{
    return 0.2126f * rgb[0] + 0.7152f * rgb[1] + 0.0722f * rgb[2];
}

// Kasten and Young (1989) relative optical air mass.
inline float SolarAirMass(float elevation)
{
    const float e = std::max(elevation, 0.0f);
    constexpr float degrees = 57.29577951308232f;
    return 1.0f / (std::sin(e) + 0.50572f * std::pow(e * degrees + 6.07995f, -1.6364f));
}

// Direct sun at normal incidence; zero once the disc's centre sets.
inline float SunIlluminance(float elevation)
{
    if(elevation <= 0.0f) return 0.0f;
    return kSolarIlluminance * std::exp(-kSolarExtinction * SolarAirMass(elevation));
}

inline float SkyIlluminance(float elevation)
{
    return kTwilightSkyIlluminance + kDaySkyIlluminance * std::pow(std::sin(std::max(elevation, 0.0f)), 0.8f);
}

// Sun colour with unit luminance: the zenith hue through the physical sky's
// transmittance relative to the zenith, so the light on surfaces takes the
// colour of the sun's disc in the sky. A low sun loses its blue first.
inline void SunHue(float elevation, float hue[3])
{
    const Render::AtmosphereParameters atmosphere;
    float low[3], zenith[3];
    Render::AtmosphereTransmittance(atmosphere, atmosphere.observerAltitude, std::sin(std::max(elevation, 0.0f)), low);
    Render::AtmosphereTransmittance(atmosphere, atmosphere.observerAltitude, 1.0f, zenith);
    for(int c = 0; c < 3; ++c) hue[c] = kZenithSunHue[c] * low[c] / zenith[c];
    const float luminance = std::max(DaylightLuminance(hue), 1e-6f);
    for(int c = 0; c < 3; ++c) hue[c] /= luminance;
}

struct DaylightBalance
{
    // Share of a horizontal surface's light that comes from the direct sun.
    float directShare = 0.0f;
    // Illuminance of a horizontal surface, lux.
    float horizontal = 0.0f;
    float sunHue[3]{1.0f, 1.0f, 1.0f};
    // Tint of the sky's irradiance relative to the classic ambient hue.
    float skyTint[3]{1.0f, 1.0f, 1.0f};
};

// incidence: the cosine between the shading light direction and the vertical,
// which may stay above the sun's own elevation; directTransmission: the share
// of the direct beam that clouds and rain let through; cloudCover: the share of
// the sky they cover.
inline DaylightBalance ResolveDaylight(float elevation, float incidence, float directTransmission, float cloudCover)
{
    DaylightBalance result;
    directTransmission = std::clamp(directTransmission, 0.0f, 1.0f);
    cloudCover = std::clamp(cloudCover, 0.0f, 1.0f);
    const float clearDirect = SunIlluminance(elevation) * std::clamp(incidence, 0.0f, 1.0f);
    const float clearSky = SkyIlluminance(elevation);
    const float direct = clearDirect * directTransmission;
    const float diffuse = clearSky * (1.0f - cloudCover) + kOvercastDiffuse * cloudCover * (clearDirect + clearSky);
    result.horizontal = direct + diffuse;
    result.directShare = result.horizontal > 0.0f ? direct / result.horizontal : 0.0f;
    SunHue(elevation, result.sunHue);
    float clear = std::clamp(elevation / kSkyTintElevation, 0.0f, 1.0f);
    clear = clear * clear * (3.0f - 2.0f * clear);
    for(int c = 0; c < 3; ++c)
        result.skyTint[c] = 1.0f + (kClearSkyTint[c] + (kOvercastSkyTint[c] - kClearSkyTint[c]) * cloudCover - 1.0f) * clear;
    return result;
}
} // namespace Priston::Presentation
