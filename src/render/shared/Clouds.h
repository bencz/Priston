#pragma once

#include <cstdint>
#include <vector>

namespace Priston::Render
{
// Procedural clouds of the physical sky (atmosphere.frag's sky pass, after
// Schneider's Nubis): a cumulus layer between kCloudBottom and kCloudBottom +
// kCloudThickness above the ground, shaped by tiling noise and a coverage that
// follows the weather. Lengths in km.
inline constexpr float kCloudBottom = 1.5f;
inline constexpr float kCloudThickness = 2.5f;
// Kilometres the noise volume spans before it repeats; the coverage pattern
// spans kCloudCoverageTile.
inline constexpr float kCloudNoiseTile = 12.0f;
inline constexpr float kCloudCoverageTile = 60.0f;
// Extinction of the densest cloud per km.
inline constexpr float kCloudExtinction = 40.0f;
// Wind along +x and +z, km per second.
inline constexpr float kCloudWind[2] = {0.012f, 0.004f};
// World units per km: a character, 45 units, stands about 1.8 m tall.
inline constexpr float kWorldUnitsPerKilometre = 25000.0f;

// Share of the visible sky a fair-weather sky's clouds cover, unless its sky
// block names its own ("Clouds:"), and the share as the weather clouds over.
inline constexpr float kFairWeatherCloudCover = 0.25f;
inline constexpr float kOvercastCloudCover = 0.95f;
// The density's coverage parameter (clouds.glsl) that covers a share of the
// visible sky, from the share measured over the noise volume: the visible sky
// fills faster than the ground, since low views cross many km of the layer.
float CloudCoverageForSky(float skyShare);
// The coverage parameter from the fair-weather share of the visible sky and
// the weather's cloud and rain blends: overcast as the clouds gather, closed
// by a stratus deck in rain.
float CloudCoverage(float fairWeather, float cloud, float rain);
// Density scale: rain clouds are darker below.
float CloudDensity(float rain);

// The cloud pass renders one texel in kCloudUpdatePhases each frame (an
// ordered 8x4 pattern) and blends it with its history: at 60 frames per
// second a texel renders twice a second, while the wind moves the clouds by
// less than a texel.
inline constexpr unsigned kCloudUpdatePhases = 32;
// The clouds' shadow map: kCloudShadowSize^2 texels of transmittance over
// kCloudShadowExtent km of ground around the camera (62.5 m per texel).
inline constexpr int kCloudShadowSize = 256;
inline constexpr float kCloudShadowExtent = 16.0f;

// Tiling noise volume of size^3 RGBA8 texels: R Perlin-Worley (the clouds'
// shape), G, B and A Worley fBm at rising frequencies (the eroding detail).
inline constexpr unsigned kCloudNoiseSize = 64;
std::vector<std::uint8_t> GenerateCloudNoise(unsigned size);
// The noise channels at a point of the unit cube (wrapping), as the volume
// stores them before quantization.
void CloudNoise(float x, float y, float z, float rgba[4]);
} // namespace Priston::Render
