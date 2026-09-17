#pragma once

#include "render/scene/RenderMesh.h"

namespace Priston::Render
{
// The current vertex contract has exactly one bone per vertex. Cache local
// boxes per (batch, bone), then transform boxes instead of skinning every vertex
// on the CPU. Invalid input leaves bounds unknown (visible), never undersized.
class SkinnedBounds
{
public:
    void Build(const std::vector<SkinnedVertex>& vertices,
        const std::vector<unsigned int>& indices, const std::vector<MeshBatch>& batches);
    void Update(const std::vector<float>& palette, std::vector<MeshBatch>& batches) const;
    void Clear() { ranges_.clear(); boxes_.clear(); }

private:
    struct BoneBox
    {
        unsigned int bone = 0;
        float minimum[3] = {}, maximum[3] = {};
    };
    struct Range
    {
        std::size_t first = 0, count = 0;
        unsigned int firstIndex = 0, indexCount = 0;
        bool valid = false;
    };
    std::vector<Range> ranges_;
    std::vector<BoneBox> boxes_;
};
}
