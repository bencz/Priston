#pragma once

#include "render/scene/RenderMesh.h"
#include "render/shared/PassConstants.h"

namespace Priston::Render
{
// Volumetric light (volumetric.frag). Distances are renderer world units.
inline constexpr float kVolumetricDensity = 0.0003f;
// Density halves every ln(2) / falloff units above the player's ground.
inline constexpr float kVolumetricHeightFalloff = 1.0f / 220.0f;
// Sunlight scatters within this distance of the camera (the near and middle
// cascades); lamps throughout the grid.
inline constexpr float kVolumetricDistance = 1000.0f;
// The froxel grid's slices run exponentially from the near to the far distance.
inline constexpr float kVolumetricNear = 10.0f;
inline constexpr float kVolumetricFar = 3000.0f;
// Slices of the High and Low quality.
inline constexpr int kVolumetricSlices = 64;
inline constexpr int kVolumetricLowSlices = 32;
// Share of the current frame in the accumulated in-scattering: about eight
// frames of jittered samples.
inline constexpr float kVolumetricCurrentWeight = 0.0625f;
// Forward scattering: shafts are brightest looking toward the sun.
inline constexpr float kVolumetricAnisotropy = 0.7f;
// Scattered radiance per unit of the environment's sunlight multiplier. The
// daylight balance gives the sun about 0.85 at noon (the classic split 0.34):
// 0.3 keeps the haze slightly softer than it was under the classic split.
inline constexpr float kVolumetricIntensity = 0.3f;
// Lamps scatter isotropically: a lamp that shows a white surface at light
// multiplier m (irradiance pi m) gives radiance density * m / 4 per unit.
inline constexpr float kVolumetricLampIntensity = 1.0f;

// Columns and rows of the froxel grid over a width x height scene: square
// tiles of at least eight pixels, about 64 rows.
void VolumetricGrid(int width, int height, unsigned int *columns, unsigned int *rows);

// Pass constants for a width x height scene and its camera depth:
// viewProjection and camera as for the occlusion pass, the previous frame's
// (null when the history does not continue the view), the ground height under
// the player, the grid's slices and, for sunlight, the three cascade matrices
// and their receiver coverage, the unit vector toward the sun and the sunlight
// multiplier. Without cascade matrices no sunlight scatters (lamps only).
bool BuildVolumetricConstants(const float viewProjection[16], const float camera[3],
    const float previousViewProjection[16], const float previousCamera[3], const float lightMatrices[3][16],
    const float coverage[3], const float toSun[3], const float sunlight[3], float groundHeight, unsigned int phase,
    int width, int height, int slices, VolumetricShaderConstants *constants);

// Chooses up to kMaxVolumetricLamps authored map lamps (the player's fill
// light and effect lights have no visible emitter) whose range meets the view,
// the strongest and nearest first, and writes them to the constants. Returns
// their number.
unsigned int SelectVolumetricLamps(const FramePointLights &candidates, const float viewProjection[16],
    const float camera[3], VolumetricShaderConstants *constants);
} // namespace Priston::Render
