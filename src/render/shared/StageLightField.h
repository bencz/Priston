#pragma once

#include "render/scene/RenderMesh.h"

#include <cstdint>
#include <vector>

namespace Priston::Render
{
// The authored light of a stage's floors, sampled under actors: a character in
// a dark alley or under a canopy takes the share of the sky's ambient its floor
// shows relative to the stage's typical floor, as the classic world baked it. Floors are depth-writing,
// occluding (opaque or classic alpha-blended), upward-or-downward facing
// triangles (|n.y| >= kStageFloorFacing) without alpha cut-outs. Light is the luminance of the
// display-referred vertex light.
inline constexpr float kStageFloorCell = 128.0f;
inline constexpr float kStageFloorFacing = 0.6f;
// A floor counts from kStageFloorBelow under the actor to kStageFloorAbove over it.
inline constexpr float kStageFloorAbove = 40.0f;
inline constexpr float kStageFloorBelow = 400.0f;
// Taps around the actor, so that crossing a triangle edge does not flicker.
inline constexpr float kStageFloorSpread = 24.0f;
// The reference level is this area quantile of the floors' light: actors on
// floors at least as bright as the stage's typical floor keep the full ambient,
// so the classic characters keep their authored level (Ricarten's median floor
// is 0.86, the 90th percentile 1.0).
inline constexpr float kStageFloorReferenceQuantile = 0.5f;
inline constexpr float kStageFloorMinimumShare = 0.2f;

class StageLightField
{
public:
    void Build(const std::vector<WorldVertex> &vertices, const std::vector<unsigned int> &indices,
        const std::vector<MeshBatch> &batches);
    void Clear();
    bool Empty() const { return triangles_.empty(); }
    // Light and height of the highest floor under (x, z) within the actor window
    // around y; false without one.
    bool Sample(float x, float y, float z, float *light, float *height = nullptr) const;
    // The floor light under the position, averaged over taps around it.
    bool FloorLight(const float position[3], float *light) const;
    // The floor light under the position relative to the reference level,
    // clamped to [kStageFloorMinimumShare, 1]; false without a floor.
    bool AmbientShare(const float position[3], float *share) const;
    float ReferenceLevel() const { return referenceLevel_; }
    std::size_t FloorTriangles() const { return triangles_.size(); }

private:
    struct Triangle
    {
        float x[3], y[3], z[3], light[3];
    };
    std::vector<Triangle> triangles_;
    std::vector<std::uint32_t> cellStart_, cellTriangles_;
    float minimumX_ = 0.0f, minimumZ_ = 0.0f;
    int columns_ = 0, rows_ = 0;
    float referenceLevel_ = 0.0f;
};
}
