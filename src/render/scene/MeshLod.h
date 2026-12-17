#pragma once

#include "render/scene/RenderMesh.h"
#include "render/scene/WorldBatchState.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace Priston::Render
{
// Main-view error budget in pixels. A coarser level is entered only below
// kLodCoarsenFraction of it, so the selection cannot oscillate at the boundary.
inline constexpr float kLodPixelError = 1.0f;
inline constexpr float kLodCoarsenFraction = 0.75f;
inline constexpr float kLodFadeSeconds = 0.3f;
// Smaller batches gain little and their borders dominate them.
inline constexpr unsigned int kMinLodTriangles = 256;
// World units; a level above this is useless below the fog distance.
inline constexpr float kMaxLodError = 16.0f;
// Normal xyz, baked light rgb / 255 and UV0, in that order per vertex.
inline constexpr unsigned int kMeshLodAttributeCount = 8;

// Copied simplification input, so levels can be generated on a worker thread
// while the mesh keeps drawing its base ranges.
struct MeshLodInput
{
    std::size_t vertexCount = 0;
    std::vector<float> positions;
    std::vector<float> attributes;
    // meshopt_SimplifyVertex_Lock per vertex; empty when nothing is locked.
    std::vector<unsigned char> locks;
    // One entry per batch; ineligible batches have no indices.
    std::vector<std::vector<unsigned int>> batches;
    // Batches simplified together; empty simplifies each batch on its own.
    std::vector<std::vector<std::size_t>> groups;
};

struct MeshLodLevels
{
    struct Batch
    {
        std::vector<unsigned int> indices[kMaxBatchLodLevels];
        float error[kMaxBatchLodLevels] = {};
        unsigned int count = 0;
    };
    std::vector<Batch> batches;
    std::size_t vertexCount = 0;
};

// Opaque, depth-writing, non-late batches of at least kMinLodTriangles.
bool BatchSupportsLod(const MeshBatch &batch);
// Reorders the triangles of an opaque, depth-writing batch (indices: its indexCount entries) for the GPU's
// post-transform vertex cache (meshoptimizer); a blended batch keeps its authored order, which its blending shows.
void OptimizeBatchTriangleOrder(const MeshBatch &batch, unsigned int *indices, std::size_t vertexCount);
// kLodCellSize-unit XZ cells group the batches of different materials for
// simplification, so a cell of many small materials still reaches the
// kMinLodTriangles threshold; each batch keeps its own triangles and borders.
inline constexpr float kLodCellSize = 512.0f;
// regions, when given, holds one id per vertex (the dominant skinning joint);
// every vertex of a triangle whose corners lie in different regions is locked,
// so joint bands keep their full deformation detail.
// groupByCell groups eligible batches by the kLodCellSize cell of their bounds.
MeshLodInput CaptureMeshLodInput(const std::vector<WorldVertex> &vertices, const std::vector<unsigned int> &indices,
    const std::vector<MeshBatch> &batches, const std::vector<std::uint32_t> *regions = nullptr,
    bool groupByCell = false);
// Deterministic for an input regardless of worker count. Borders of each batch's
// triangle set stay fixed, so neighbouring cells and materials cannot crack.
// Returns no batches when cancelled. With one worker the groups run on the
// calling thread; otherwise they spread over the job system's background work.
MeshLodLevels BuildMeshLods(const MeshLodInput &input, const std::atomic<bool> *cancel = nullptr,
    unsigned int workers = 0);
// Appends the levels after the base indices, level-major in batch order, and
// records each batch's ranges. Fails without changes for a foreign or applied mesh.
bool AppendLodLevels(std::vector<unsigned int> &indices, std::vector<MeshBatch> &batches, std::size_t vertexCount,
    const MeshLodLevels &levels);

// Generation requests run as background jobs of the job system, whose fixed
// pool keeps loading many models from oversubscribing the CPU.
class MeshLodJob
{
public:
    bool Ready() const { return ready_.load(std::memory_order_acquire); }
    // Valid once Ready(); an empty result means failure or cancellation.
    MeshLodLevels Take() { return std::move(result_); }
    void Cancel() { cancel_.store(true, std::memory_order_relaxed); }

private:
    friend class MeshLodJobs;
    friend std::shared_ptr<MeshLodJob> SubmitMeshLods(MeshLodInput input);
    std::shared_ptr<const MeshLodInput> input_;
    std::atomic<bool> cancel_{false};
    std::atomic<bool> ready_{false};
    MeshLodLevels result_;
};
// Null when the input has no eligible batch.
std::shared_ptr<MeshLodJob> SubmitMeshLods(MeshLodInput input);

// Pixels spanned by one world unit at the bound corner nearest the camera plane.
// Infinite when that corner lies within one unit of, or behind, the camera.
float BatchPixelsPerUnit(const MeshBatch &batch, const float worldViewProjection[16], int width, int height);

// The 4x4 ordered dither evaluated by the stage pixel shaders for lodParameters.x.
bool LodDitherKeeps(unsigned int x, unsigned int y, float dither);

class BatchLodState;

// One draw's selection input: the drawn instance's persistent state, the
// presentation time since its previous draw and the viewport errors are measured in.
struct LodView
{
    BatchLodState *state = nullptr;
    float elapsedSeconds = 0.0f;
    int width = 0;
    int height = 0;
};

// Level selection and cross-fade state of one drawn instance, parallel to its batches.
class BatchLodState
{
public:
    // Chooses each batch's level for this view, advances cross-fades by the
    // elapsed presentation time (clamped to 0..0.1 s) and records the ranges.
    void Apply(std::vector<WorldBatchState> &batches, const float worldViewProjection[16], int width, int height,
        float elapsedSeconds);
    // Directional casters use the finer level of an active cross-fade, so every
    // visible receiver is covered by geometry at least as detailed as its own.
    bool ShadowRange(std::size_t batch, unsigned int *firstIndex, unsigned int *indexCount) const;
    void Reset() { entries_.clear(); }

private:
    struct Entry
    {
        unsigned char level = 0;
        unsigned char previous = 0;
        float fade = 1.0f;
        unsigned int shadowFirst = 0;
        unsigned int shadowCount = 0;
    };
    std::vector<Entry> entries_;
};
}
