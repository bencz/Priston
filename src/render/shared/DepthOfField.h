#pragma once

#include "render/shared/PassConstants.h"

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

// The aperture's extent toward angle (radians), a fraction of the circle's;
// mirrors Aperture in depth_of_field.frag.
float DepthOfFieldAperture(float angle);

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
