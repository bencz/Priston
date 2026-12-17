#pragma once

#include "render/scene/RenderMesh.h"

#include <array>
#include <cstdint>
#include <vector>

namespace Priston::Render
{
// Point lights are assigned to screen tiles and camera-distance slices once per
// view, so every pixel evaluates exactly the lights that reach its cluster.
inline constexpr unsigned int kLightClusterColumns = PRISTON_LIGHT_CLUSTER_COLUMNS;
inline constexpr unsigned int kLightClusterRows = PRISTON_LIGHT_CLUSTER_ROWS;
inline constexpr unsigned int kLightClusterSlices = PRISTON_LIGHT_CLUSTER_SLICES;
inline constexpr unsigned int kLightClusterCount = kLightClusterColumns * kLightClusterRows * kLightClusterSlices;
inline constexpr unsigned int kLightClusterWords = 16;
inline constexpr unsigned int kLightClusterTableWords = kMaxFramePointLights * kLightClusterWords;
inline constexpr unsigned int kLightClusterMaskWords = 4;
inline constexpr unsigned int kLightClusterBufferWords = kLightClusterTableWords + kLightClusterCount * kLightClusterMaskWords;
inline constexpr float kLightClusterNear = static_cast<float>(PRISTON_LIGHT_CLUSTER_NEAR);
inline constexpr float kLightClusterFar = 16384.0f;
static_assert(kMaxFramePointLights <= 32 * kLightClusterMaskWords, "a cluster mask holds every frame light");

// One uint buffer: kLightClusterWords for each of kMaxFramePointLights (float
// bits: position and 1/range^2, color, shadow slot or -1, authored-lamp
// incidence, photometric falloff and emitting sphere radius, the colour as
// photometric receivers take it; unused lights zero), then one 128-bit mask of
// the reaching lights per cluster.
struct LightClusterData
{
    std::vector<std::uint32_t> words;
    // x viewport width (zero: no clusters, also when no light reaches the
    // view), y viewport height, z slice scale, w slice bias.
    float parameters[4] = {};
};

// Assigns frame lights to clusters of the view described by the draw constants
// (world-view-projection, camera position, resident point-shadow slots).
void BuildLightClusters(const FramePointLights &lights, const StageShaderConstants &constants,
    float width, float height, LightClusterData &out);

// Reuses cluster data for draws of one view that share a light set. Each entry
// keeps a generation so backends upload a slot only when its data changed.
class LightClusterCache
{
public:
    static constexpr unsigned int kSlots = 4;
    struct Resolved
    {
        unsigned int slot = 0;
        std::uint64_t generation = 0;
        const LightClusterData *data = nullptr;
    };
    Resolved Resolve(const FramePointLights &lights, const StageShaderConstants &constants, float width, float height);
    void Clear();

private:
    struct Entry
    {
        // The view and, for lights without a revision, their contents.
        std::vector<float> key;
        std::uint64_t revision = 0;
        LightClusterData data;
        std::uint64_t generation = 0;
        std::uint64_t used = 0;
    };
    std::array<Entry, kSlots> entries_;
    std::uint64_t clock_ = 0, generation_ = 0;
};
}
