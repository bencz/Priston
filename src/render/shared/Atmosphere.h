#pragma once

#include "render/shared/PassConstants.h"

namespace Priston::Render
{
// Earth's atmosphere for the physical sky (atmosphere.frag, after Hillaire
// 2020): lengths in kilometres, coefficients per kilometre. Rayleigh and Mie
// densities fall off exponentially; ozone absorbs in a tent around 25 km.
struct AtmosphereParameters
{
    float bottomRadius = 6360.0f;
    float topRadius = 6460.0f;
    float rayleighScattering[3] = {5.802e-3f, 13.558e-3f, 33.1e-3f};
    float rayleighScaleHeight = 8.0f;
    float mieScattering = 3.996e-3f;
    float mieExtinction = 4.40e-3f;
    float mieScaleHeight = 1.2f;
    float mieAnisotropy = 0.8f;
    float ozoneAbsorption[3] = {0.650e-3f, 1.881e-3f, 0.085e-3f};
    float ozoneCenter = 25.0f;
    float ozoneHalfWidth = 15.0f;
    float groundAlbedo = 0.3f;
    // Height of the viewer above the ground.
    float observerAltitude = 0.2f;
};

// The atmosphere with turbidity times the clear day's aerosols (Mie density).
AtmosphereParameters AtmosphereForTurbidity(float turbidity);

// Share of the light reaching space from altitude (km) along a direction whose
// cosine with the zenith is cosZenith; zero where the ray meets the ground.
void AtmosphereTransmittance(const AtmosphereParameters &atmosphere, float altitude, float cosZenith, float rgb[3]);

// Lookup tables: transmittance by altitude and zenith angle, the multiple
// scattering of every order beyond the first by altitude and sun angle, and
// the sky's radiance around the viewer by world direction.
inline constexpr int kAtmosphereTransmittanceWidth = 256;
inline constexpr int kAtmosphereTransmittanceHeight = 64;
inline constexpr int kAtmosphereMultipleScatteringSize = 32;
inline constexpr int kAtmosphereSkyViewWidth = 256;
inline constexpr int kAtmosphereSkyViewHeight = 128;

// Sky-view coordinates of a unit world direction (y up): u the azimuth around
// y, v the elevation with resolution concentrated at the horizon. The table
// wraps in u.
void AtmosphereSkyViewUv(const float direction[3], float uv[2]);
void AtmosphereSkyViewDirection(const float uv[2], float direction[3]);
// The cloud image's coordinates of a direction above the horizon and back: u the azimuth (wrapping), v the square root
// of the elevation's share of a right angle (0 at the horizon), so the low sky the camera looks at holds most of the
// texels.
void AtmosphereCloudsUv(const float direction[3], float uv[2]);
void AtmosphereCloudsDirection(const float uv[2], float direction[3]);

// Classic scene light per sky-view radiance: the clear sky's zenith at noon
// takes the level of the painted day domes.
inline constexpr float kAtmosphereRadianceScale = 6.0f;
// The moon's disc: about three times its true angular radius, so it reads at
// the game's field of view, and the radiance of its fully lit face.
inline constexpr float kMoonAngularRadius = 0.013f;
inline constexpr float kMoonDiscRadiance = 2.0f;
// The night's sights at full dark (NightShare in Clouds.h): the stars' and the
// aurora's brightness in sky-view radiance.
inline constexpr float kStarLevel = 0.05f;
inline constexpr float kAuroraLevel = 0.05f;
// The cirrus's share of a clear sky, and how far an overcast sky turns grey
// without drawn clouds. The cirrus's drift wraps every kCirrusTile km, where
// each of its noise scales (stage.frag) repeats; the sky's clock, which waves
// the aurora and twinkles the stars, every kSkyClockPeriod seconds, where both
// repeat.
inline constexpr float kClearCirrus = 0.5f;
inline constexpr float kOvercastSkyGrey = 0.85f;
inline constexpr double kCirrusTile = 250.0;
// A lightning strike's glow stands kFlashElevation (its direction's sine) above
// the horizon, at kFlashCloudLevel times the flash (sky-view radiance) on the
// clouds' body.
inline constexpr float kFlashElevation = 0.35f;
inline constexpr float kFlashCloudLevel = 0.67f;
inline constexpr double kSkyClockPeriod = 500.0;
// The rainbow: a light rain with the sun low enough for the bow (about 42
// degrees around the antisolar point) to stand above the horizon and shining
// through the clouds. It needs a third of the sun, fades in over the first
// kRainbowRainStart of the rain and out from kRainbowRainFadeStart over
// kRainbowRainFade, and stands while the sun's elevation (radians) lies
// between zero and kRainbowRadius, fading over kRainbowLeastSun and
// kRainbowSunFade.
inline constexpr float kRainbowSunShare = 3.0f;
inline constexpr float kRainbowRainStart = 0.08f;
inline constexpr float kRainbowRainFadeStart = 0.4f;
inline constexpr float kRainbowRainFade = 0.35f;
inline constexpr float kRainbowRadius = 0.73f;
inline constexpr float kRainbowLeastSun = 0.05f;
inline constexpr float kRainbowSunFade = 0.1f;
float RainbowStrength(float sunThrough, float rain, float sunElevation);

// The morning mist (after Etervale's): a field's strength times the hour's share, rising from kMistStartMinute to its
// thickest at kMistPeakMinute and lifting by kMistEndMinute (game minutes of the day).
inline constexpr float kMistStartMinute = 3.0f * 60.0f;
inline constexpr float kMistPeakMinute = 4.5f * 60.0f;
inline constexpr float kMistEndMinute = 8.0f * 60.0f;
float MorningMist(float strength, float dayMinute);
// The weather's distance fog over the field's: in full rain it starts at kRainFogStart of its distance and grows
// kRainFogDensity times as dense; a mist of strength 1 at its thickest brings it to 1 / (1 + kMistFogNear) of its
// distance and makes it 1 + kMistFogDensity times as dense, and the volumetric light's air 1 + kMistShafts times, so a
// low morning sun draws shafts through it. startScale scales the fog's start, densityScale its rate.
inline constexpr float kRainFogStart = 0.35f;
inline constexpr float kRainFogDensity = 4.0f;
inline constexpr float kMistFogNear = 2.0f;
inline constexpr float kMistFogDensity = 2.0f;
inline constexpr float kMistShafts = 3.0f;
void WeatherFog(float rain, float mist, float *startScale, float *densityScale);
// Share of the sky's colour painted distant scenery (hills) takes through the air.
inline constexpr float kSceneryAerial = 0.35f;
// Moonlight of the stylized night relative to the sun, its tint, and the
// faint glow that keeps a moonless sky from black.
inline constexpr float kMoonSkyIlluminance = 0.05f;
inline constexpr float kMoonSkyColor[3] = {0.65f, 0.78f, 1.0f};
inline constexpr float kNightSkyGlow = 0.0012f;

// Constants of the lookup-table passes for a width x height target. toSun and
// toMoon are unit world directions; the illuminances scale each light.
void BuildAtmosphereConstants(const AtmosphereParameters &atmosphere, const float toSun[3], float sunIlluminance,
    const float toMoon[3], float moonIlluminance, int width, int height, AtmosphereShaderConstants *constants);
} // namespace Priston::Render
