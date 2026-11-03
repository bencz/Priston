#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace Priston::Render
{
// Rain in the scene (after Etervale's PristonRain): streaks of a fixed buffer of drops, each placed by its seed in a box
// of the world that wraps around a centre ahead of the eye, falling and drifting with the wind by time alone, so no drop
// moves on the CPU, in a near and a far box, their count following the rain; and splashes on the surfaces around the
// player. The rain occlusion map (the highest surface of every cell around the camera, roofs included) hides the part
// of a streak under a roof or the ground. Lengths in world units (a character stands about 45 tall).
inline constexpr int kRainNearDrops = 18000;
inline constexpr int kRainFarDrops = 10000;
inline constexpr float kRainNearBox = 900.0f;
inline constexpr float kRainFarBox = 2600.0f;
inline constexpr float kRainBoxHeight = 900.0f;
inline constexpr float kRainVolumeAhead = 240.0f;
// Falling speed (units per second), the time a streak spans, a drop's width and the least width on screen at 1080
// lines, and a streak's opacity.
inline constexpr float kRainFallSpeed = 850.0f;
inline constexpr float kRainStreakSeconds = 1.0f / 26.0f;
inline constexpr float kRainDropWidth = 0.5f;
inline constexpr float kRainStreakPixels = 1.3f;
inline constexpr float kRainOpacity = 0.38f;
// The occlusion map: kRainOcclusionCells^2 cells of kRainOcclusionCellSize units, kept toroidally (cell x, z at
// x & (cells-1), z & (cells-1)); a cell with no surface holds kRainNoSurface.
inline constexpr int kRainOcclusionCells = 256;
inline constexpr float kRainOcclusionCellSize = 8.0f;
inline constexpr float kRainNoSurface = -1.0e8f;
// Splashes alive at full rain.
inline constexpr int kRainMaxSplashes = 520;

// A drop of the fixed buffer: its seed (x, z: place in the box, y: height phase, w: speed and brightness draw) and the
// corner of its streak (x: side -1 or 1, y: 0 head, 1 tail, z: layer 0 near, 1 far).
struct RainDropVertex
{
    float seed[4];
    float corner[4];
};
// A corner of a splash quad: xyz its world position, w the splash's age (0..1); its corner (-1..1), kind (0 ring, 1
// spray) and opacity.
struct RainSplashVertex
{
    float position[4];
    float shape[4];
};

// The drops' vertices, four a drop, the near layer first; the same seeds on every run.
std::vector<RainDropVertex> BuildRainDrops();

// A frame's rain, from the presentation (RainPresentation).
struct RainFrame
{
    // The share of the drops falling (0..1) and the seconds since the rain began.
    float rain = 0.0f;
    float clock = 0.0f;
    // The wind (units per second along x and z) and the camera's smoothed velocity (units per second).
    float wind[2] = {};
    float cameraVelocity[3] = {};
    // A lit drop's radiance (the scene's pre-exposed linear light).
    float radiance[3] = {};
    // The occlusion map's cells (kRainOcclusionCells^2, texture order), the world point it is centred on, whether
    // every cell around it was read, and a number that changes whenever a cell changes.
    const float *occlusion = nullptr;
    float occlusionCentre[2] = {};
    bool occlusionReady = false;
    std::uint64_t occlusionGeneration = 0;
    const RainSplashVertex *splashes = nullptr;
    std::size_t splashVertices = 0;
};
} // namespace Priston::Render
