#pragma once

#include "render/shared/PassConstants.h"

namespace Priston::Render
{
// Screen-space ambient occlusion and contact shadows of the camera's opaque
// depth (ambient_occlusion.frag). Distances are renderer world units (game Q8
// divided by fONE); a character stands about 45 units tall.
inline constexpr float kAmbientOcclusionRadius = 24.0f;
// Largest screen radius as a fraction of the target height: close surfaces
// keep the sampling cost of a distant one.
inline constexpr float kAmbientOcclusionMaxScreenRadius = 0.12f;
inline constexpr float kAmbientOcclusionFadeStart = 1500.0f;
inline constexpr float kAmbientOcclusionFadeEnd = 2500.0f;
inline constexpr float kContactShadowLength = 5.0f;
inline constexpr float kContactShadowThickness = 3.0f;
inline constexpr float kContactShadowFadeEnd = 900.0f;
// Relative camera-distance difference above which two surfaces do not share
// occlusion in the filter and the stage upsample.
inline constexpr float kAmbientOcclusionDistanceTolerance = 0.04f;

// PRISTON_AMBIENT_OCCLUSION and PRISTON_CONTACT_SHADOWS: "off", "0" or "false"
// disable the effect; it is enabled otherwise.
bool ParseScreenSpaceSetting(const char *value);

// True when two world-to-clip matrices of a camera at camera[3] show the same
// view. The stage takes the legacy rotation matrix and actors the angle-based
// camera: equal views whose fixed-point rounding differs by far less than half
// a percent of each column, compared relative to the camera.
bool SameCameraView(const float left[16], const float right[16], const float camera[3]);

// Matrix of camera-relative positions: viewProjection times a translation by camera.
void CameraRelativeMatrix(const float viewProjection[16], const float camera[3], float relative[16]);

// Inverts a column-major 4x4 matrix; false when it is singular.
bool InvertMatrix4(const float matrix[16], float inverse[16]);

// Pass constants for a camera-depth target of width x height. viewProjection
// maps world positions to Direct3D clip space for a camera at camera[3];
// toSun is null when contact shadows are off. False when the matrix cannot be
// inverted.
bool BuildAmbientOcclusionConstants(const float viewProjection[16], const float camera[3], int width, int height,
    const float *toSun, AmbientOcclusionShaderConstants *constants);
} // namespace Priston::Render
