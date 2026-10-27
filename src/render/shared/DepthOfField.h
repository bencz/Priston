#pragma once

#include "render/shared/PassConstants.h"

#include <vector>

namespace Priston::Render
{
// Depth of field around the player (depth_of_field.frag). Radii are fractions
// of the target height. The sharp range runs from kDepthOfFieldNearStart times
// the player's view depth to kDepthOfFieldFarStart times it, but never ends
// before kDepthOfFieldFarMinimum world units: the game's low camera puts the
// whole playfield behind the player, and only distant scenery may soften.
inline constexpr float kDepthOfFieldFarRadius = 0.005f;
inline constexpr float kDepthOfFieldNearRadius = 0.016f;
inline constexpr float kDepthOfFieldNearStart = 0.5f;
inline constexpr float kDepthOfFieldFarStart = 1.5f;
inline constexpr float kDepthOfFieldFarMinimum = 2400.0f;
// The aperture that shapes the bokeh: kDepthOfFieldBlades straight blades
// (a vertex toward kDepthOfFieldBladeRotation radians), rounded by
// kDepthOfFieldRoundness (zero a polygon, one a disc), within the blur's
// circle; toward the image's corners the lens barrel clips it into a cat's eye
// (a second aperture circle displaced inward by kDepthOfFieldCatsEye of the
// radius per unit of normalized distance from the centre).
inline constexpr int kDepthOfFieldBlades = 6;
inline constexpr float kDepthOfFieldRoundness = 0.25f;
inline constexpr float kDepthOfFieldCatsEye = 0.35f;
inline constexpr float kDepthOfFieldBladeRotation = 0.0f;

// Samples per gather grow with the disc's area, two per square texel, from
// kDepthOfFieldMinSamples to kDepthOfFieldMaxSamples.
inline constexpr int kDepthOfFieldMinSamples = 8;
inline constexpr int kDepthOfFieldMaxSamples = 32;
// Entries of one spiral rotation: every sample of every count.
inline constexpr int kDepthOfFieldSpiralEntries =
    (kDepthOfFieldMaxSamples * (kDepthOfFieldMaxSamples + 1) - kDepthOfFieldMinSamples * (kDepthOfFieldMinSamples - 1)) / 2;

// The aperture's extent toward angle (radians), a fraction of the circle's.
float DepthOfFieldAperture(float angle);
// The gathers' samples for an aperture of unit radius, kDepthOfFieldSpiralEntries
// RGBA texels per row and one row per spiral rotation (kTemporalJitterPhases
// rows, rotation row * 2 pi / rows): the samples of count n start at entry
// (n (n - 1) - kDepthOfFieldMinSamples (kDepthOfFieldMinSamples - 1)) / 2.
// Sample i of n is the Vogel spiral's point at angle i * golden angle +
// rotation, stretched to the aperture's extent along it: xy its offset, z its
// distance in units of the aperture's extent, sqrt((i + 0.5) / n).
std::vector<float> BuildDepthOfFieldSpiral();

// Signed blur radius in pixels of a surface at viewDepth for a target of the
// given height: positive behind the sharp range, negative in front of it.
// Mirrors CircleOfConfusion in depth_of_field.frag; the sky (no surface in the
// camera depth) is never blurred.
float DepthOfFieldRadius(float viewDepth, float focusDepth, int height);
// Tile edge in half-resolution texels: the longest foreground radius.
int DepthOfFieldTileSize(int height);
// Pass constants for a target of width x height focused on the world point
// focus through viewProjection; phase rotates the sample spiral when rotate is
// set (a temporally accumulated frame). Fails for a focus behind the camera or
// a camera without perspective.
bool BuildDepthOfFieldConstants(const float viewProjection[16], const float focus[3], int width, int height,
    unsigned int phase, bool rotate, DepthOfFieldShaderConstants *constants);
} // namespace Priston::Render
