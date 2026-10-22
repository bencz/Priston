#pragma once

#include "render/scene/RenderMesh.h"
#include "render/shared/PassConstants.h"

namespace Priston::Render
{
// Volumetric light (volumetric.frag). Distances are renderer world units.
inline constexpr float kVolumetricDensity = 0.0003f;
// Density halves every ln(2) / falloff units above the player's ground.
inline constexpr float kVolumetricHeightFalloff = 1.0f / 220.0f;
inline constexpr float kVolumetricDistance = 1000.0f;
// Samples per ray of the High and Low quality.
inline constexpr int kVolumetricSteps = 16;
inline constexpr int kVolumetricLowSteps = 8;
// Share of the current frame in the accumulated in-scattering: about eight
// frames of jittered samples.
inline constexpr float kVolumetricCurrentWeight = 0.125f;
// Forward scattering: shafts are brightest looking toward the sun.
inline constexpr float kVolumetricAnisotropy = 0.7f;
// Scattered radiance per unit of the environment's sunlight multiplier. The
// daylight balance gives the sun about 0.85 at noon (the classic split 0.34):
// 0.3 keeps the haze slightly softer than it was under the classic split.
inline constexpr float kVolumetricIntensity = 0.3f;
// Lamps scatter isotropically: a lamp that shows a white surface at light
// multiplier m (irradiance pi m) gives radiance density * m / 4 per unit.
inline constexpr float kVolumetricLampIntensity = 1.0f;

// Pass constants for a camera-depth target of width x height: viewProjection
// and camera as for the occlusion pass, the ground height under the player
// and, for sunlight, the three cascade matrices and their receiver coverage,
// the unit vector toward the sun and the sunlight multiplier, and the samples
// per ray. Without cascade matrices the pass marches no sunlight (lamps only).
bool BuildVolumetricConstants(const float viewProjection[16], const float camera[3],
    const float lightMatrices[3][16], const float coverage[3], const float toSun[3], const float sunlight[3],
    float groundHeight, unsigned int phase, int width, int height, int steps, VolumetricShaderConstants *constants);

// Chooses up to kMaxVolumetricLamps authored map lamps (the player's fill
// light and effect lights have no visible emitter) whose range meets the view,
// the strongest and nearest first, and writes them to the constants. Returns
// their number.
unsigned int SelectVolumetricLamps(const FramePointLights &candidates, const float viewProjection[16],
    const float camera[3], VolumetricShaderConstants *constants);
} // namespace Priston::Render
