#pragma once

#include "render/shared/PassConstants.h"

namespace Priston::Render
{
// Jitter cycle of the temporal antialiasing: Halton (2, 3) phases.
inline constexpr unsigned int kTemporalJitterPhases = 8;
// Share of the current frame in the history (Karis): kTemporalCurrentWeight up to kTemporalStillMotionPixels of
// screen motion a frame, rising to kTemporalMovingWeight at kTemporalFastMotionPixels. A camera following a walking
// character moves two or three pixels a frame; leaves in the wind and rippling water move a fraction of one and keep
// the weight at rest, where a heavier current frame shows each frame's jitter as a pulse (Etervale bf876b2).
inline constexpr float kTemporalCurrentWeight = 0.08f;
inline constexpr float kTemporalMovingWeight = 0.35f;
inline constexpr float kTemporalStillMotionPixels = 0.5f;
inline constexpr float kTemporalFastMotionPixels = 3.0f;
// Texture level-of-detail bias of jittered world draws (log2): accumulation
// filters the extra detail that would otherwise alias.
inline constexpr float kTemporalTextureBias = -0.5f;
// Contrast-adaptive sharpening of the resolved image, which accumulation softens.
inline constexpr float kTemporalSharpening = 0.5f;
// A camera that moves farther than this (renderer world units) between frames
// has cut or teleported: its history is discarded.
inline constexpr float kTemporalCameraCut = 400.0f;
// A skinned instance whose root moved farther than this is another instance
// that reused the key, or a teleport: it takes camera motion only.
inline constexpr float kTemporalInstanceJump = 64.0f;

// Motion blur: exposure as a fraction of the frame (a 90 degree shutter), the
// longest blur as a fraction of the target height; tiles span that length.
// A 180 degree shutter and 2.5% were too strong for a game camera that turns
// and follows a running player.
inline constexpr float kMotionBlurShutter = 0.25f;
inline constexpr float kMotionBlurMaxRadius = 0.01f;

// Sub-pixel offset of a phase, in normalized device coordinates of a
// width x height target.
void TemporalJitter(unsigned int phase, int width, int height, float jitter[2]);

// Resolve constants. current/previous are the unjittered world-to-clip
// matrices of this and the previous frame, camera this frame's camera position.
// Camera-relative clip of current -> clip of previous, both relative to camera.
bool ClipReprojection(const float current[16], const float previous[16], const float camera[3], float result[16]);

// width and height are the target's (the resolved history's); jitter is the
// frame's clip-space jitter (TemporalJitter) and sourceWidth/sourceHeight the
// size of the jittered frame, which may be smaller than the target.
bool BuildTemporalConstants(const float current[16], const float previous[16], const float camera[3],
    int width, int height, bool historyValid, TemporalShaderConstants *constants, const float jitter[2] = nullptr,
    int sourceWidth = 0, int sourceHeight = 0);

// Screen-space reflections: the longest ray and the thickness of a depth texel
// in world units, and the roughness where reflections have faded out.
inline constexpr float kScreenReflectionDistance = 250.0f;
inline constexpr float kScreenReflectionThickness = 6.0f;
inline constexpr float kScreenReflectionRoughness = 0.6f;

// View depth of a Direct3D clip depth for a world-to-clip matrix: for a
// perspective camera w = parameters[1] / (z - parameters[0]) and
// parameters[2] = 1; otherwise all zero and the depth is used as is.
void ViewDepthParameters(const float viewProjection[16], float parameters[3]);

// Tile size in pixels of a target height's motion blur.
int MotionBlurTileSize(int height);

// Motion blur constants of pass 0 (tile maxima); the backend sets the pass.
// shutter scales the frame's motion to the exposure.
bool BuildMotionBlurConstants(const float current[16], const float previous[16], const float camera[3],
    int width, int height, float shutter, unsigned int phase, MotionBlurShaderConstants *constants);
} // namespace Priston::Render
