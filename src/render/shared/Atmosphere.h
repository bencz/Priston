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
// The clouds over the upper hemisphere in a stereographic projection: the
// zenith at the centre, the horizon on the inscribed circle, no pole to pinch
// and twice the zenith's resolution at the horizon.
inline constexpr int kAtmosphereCloudsSize = 768;

// Sky-view coordinates of a unit world direction (y up): u the azimuth around
// y, v the elevation with resolution concentrated at the horizon. The table
// wraps in u.
void AtmosphereSkyViewUv(const float direction[3], float uv[2]);
void AtmosphereSkyViewDirection(const float uv[2], float direction[3]);
// The cloud image's coordinates of a direction above the horizon and back;
// coordinates outside the circle return the horizon in their azimuth.
void AtmosphereCloudsUv(const float direction[3], float uv[2]);
void AtmosphereCloudsDirection(const float uv[2], float direction[3]);

// Angular radius of the sun's disc (0.27 degrees).
inline constexpr float kSunAngularRadius = 0.0047f;
// Radiance of the sun's disc in sky-view units (radiance per unit
// illuminance): the sun's illuminance over its solid angle would outshine the
// classic colour domain by four orders of magnitude, so the disc keeps a
// bright but bounded level that bloom spreads into its glare.
inline constexpr float kSunDiscRadiance = 80.0f;
// Classic scene light per sky-view radiance: the clear sky's zenith at noon
// takes the level of the painted day domes.
inline constexpr float kAtmosphereRadianceScale = 6.0f;
// The moon's disc: about three times its true angular radius, so it reads at
// the game's field of view, and the radiance of its fully lit face.
inline constexpr float kMoonAngularRadius = 0.013f;
inline constexpr float kMoonDiscRadiance = 2.0f;
// Stars appear as the sun sinks from 6 to 15 degrees below the horizon.
inline constexpr float kStarsFadeStart = -0.1f;
inline constexpr float kStarsFadeEnd = -0.25f;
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
