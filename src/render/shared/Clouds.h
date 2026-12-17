#pragma once

#include "render/settings/GraphicsSettings.h"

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
// Kilometres the noise volume spans before it repeats as the clouds' shape, as
// their eroding detail and as the coverage pattern; each divides the coverage
// tile, where the field's offset wraps, so the wrap moves no cloud.
inline constexpr float kCloudNoiseTile = 12.0f;
inline constexpr float kCloudDetailTile = 1.5f;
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
// How far the cloud deck closes the low sky (atmosphere.frag, stage.frag): none
// below the coverage kDeckClosesAt, all of it kDeckCloses above.
inline constexpr float kDeckClosesAt = 0.45f;
inline constexpr float kDeckCloses = 0.35f;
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

// The cloud image's size for a quality (render/settings CloudQuality); Off keeps a token image the stage never reads.
struct CloudImageExtent
{
    int width;
    int height;
};
CloudImageExtent CloudImageSize(CloudQuality quality);
// The cloud pass marches one texel of each 2x2 block a frame (kCloudUpdatePhases phases) and blends it into the
// history moved with the clouds, by kCloudHistoryShare; a jump of the field beyond kCloudMotionReset km starts the
// clouds over.
inline constexpr unsigned kCloudUpdatePhases = 4;
inline constexpr float kCloudHistoryShare = 0.1f;
inline constexpr float kCloudMotionReset = 2.0f;
// Seconds between marches: above 60 frames a second a frame keeps the clouds of the last march, and the drift since
// then joins the next march's reprojection.
inline constexpr double kCloudMarchInterval = 1.0 / 60.0;
// The clouds' shadow map: kCloudShadowSize^2 texels of transmittance toward the sun over kCloudShadowExtent km of
// ground around the camera (23 m per texel), cast while the sine of the sun's elevation exceeds kSunCastsCloudShadows
// (clouds.glsl keeps both in step).
inline constexpr int kCloudShadowSize = 256;
inline constexpr float kCloudShadowExtent = 6.0f;
inline constexpr float kSunCastsCloudShadows = 0.05f;
// The share of the direct sun that reaches the ground through the weather's clouds (0..1), whose cover dims the light
// evenly, or kSunBreakLight of it while a break in the clouds passes the sun (sunBreak 0..1): the clouds' moving
// shadows show under a fair or broken sky and fade as it closes.
float SunThroughClouds(float cloud, float sunBreak);
// The clouds' own glow at night against the night sky's glow (kNightSkyGlow), and the night's share (0..1) for the sine
// of the sun's elevation: the night's sights fade in as the sun sinks from 2 to 12 degrees below the horizon.
inline constexpr float kNightCloudGlow = 10.0f;
float NightShare(float sunSine);

// Tiling noise volume of size^3 RGBA16F texels (half floats, so the coverage threshold that stretches the density
// shows no 8-bit terraces): R Perlin-Worley (the clouds' shape), G, B and A Worley fBm at rising frequencies (the
// eroding detail).
inline constexpr unsigned kCloudNoiseSize = 64;
std::vector<std::uint16_t> GenerateCloudNoise(unsigned size);
// The coverage pattern (clouds.glsl CloudCoverageAt): the shape channel of the noise volume's horizontal slice at
// kCloudCoverageSlice of its height, as the volume's eased lookup there read it, size^2 half floats (x along the
// first axis, z along the second).
inline constexpr float kCloudCoverageSlice = 0.37f;
std::vector<std::uint16_t> CloudCoverageSlice(const std::vector<std::uint16_t>& noise, unsigned size);
// The noise channels at a point of the unit cube (wrapping), as the volume
// stores them before quantization.
void CloudNoise(float x, float y, float z, float rgba[4]);
} // namespace Priston::Render
