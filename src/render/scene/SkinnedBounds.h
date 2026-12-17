#pragma once

#include "render/scene/RenderMesh.h"

#include <cstdint>

namespace Priston::Render
{
// Cache bind boxes per (batch, joint). Positive weighted blends lie within the
// transformed union, scaled by their weight sum, then translated by model origin.
// Invalid input leaves bounds unknown (visible), never undersized.
class SkinnedBounds
{
public:
    void Build(const std::vector<SkinnedVertex>& vertices,
        const std::vector<unsigned int>& indices, const std::vector<MeshBatch>& batches);
    void Update(const std::vector<float>& palette, std::vector<MeshBatch>& batches,
        const float* origin = nullptr) const;
    void Clear()
    {
        ranges_.clear();
        bones_.clear();
        for(int axis = 0; axis < 3; ++axis) { minimum_[axis].clear(); maximum_[axis].clear(); }
    }

private:
    struct Range
    {
        std::size_t first = 0, count = 0;
        unsigned int firstIndex = 0, indexCount = 0;
        bool valid = false;
        double minimumWeightSum = 1, maximumWeightSum = 1;
    };
    std::vector<Range> ranges_;
    // The bind boxes as arrays, one entry per box (each kernel lane takes one box).
    std::vector<std::uint32_t> bones_;
    std::vector<float> minimum_[3], maximum_[3];
};
}
