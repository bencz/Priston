#include "render/scene/SkinnedBounds.h"
#include "core/simd/SimdKernels.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace Priston::Render
{
void SkinnedBounds::Build(const std::vector<SkinnedVertex>& vertices,
    const std::vector<unsigned int>& indices, const std::vector<MeshBatch>& batches)
{
    Clear();
    struct BoneBox
    {
        unsigned int bone = 0;
        float minimum[3] = {}, maximum[3] = {};
    };
    std::vector<BoneBox> boxes_;
    ranges_.reserve(batches.size());
    for(const auto& batch : batches)
    {
        Range range{boxes_.size(), 0, batch.firstIndex, batch.indexCount, false};
        if(batch.indexCount && batch.firstIndex <= indices.size() &&
            batch.indexCount <= indices.size() - batch.firstIndex)
        {
            std::array<std::size_t, kMaxSkinningBones> slots;
            slots.fill(std::numeric_limits<std::size_t>::max());
            range.valid = true;
            for(std::size_t i = batch.firstIndex; i < std::size_t(batch.firstIndex) + batch.indexCount; ++i)
            {
                if(indices[i] >= vertices.size()) { range.valid = false; break; }
                const auto& vertex = vertices[indices[i]];
                if(!std::isfinite(vertex.position[0]) || !std::isfinite(vertex.position[1]) ||
                    !std::isfinite(vertex.position[2]))
                { range.valid = false; break; }
                double weightSum = 0;
                for(unsigned influence = 0; influence < kMaxVertexInfluences; ++influence)
                {
                    const auto weight = vertex.weights[influence];
                    if(!std::isfinite(weight) || weight < 0) { range.valid = false; break; }
                    if(weight == 0) continue;
                    const auto joint = vertex.joints[influence];
                    if(!std::isfinite(joint) || joint < 0 || joint >= kMaxSkinningBones || std::floor(joint) != joint)
                    { range.valid = false; break; }
                    weightSum += weight;
                    const auto bone = static_cast<unsigned int>(joint);
                    auto& slot = slots[bone];
                    if(slot == std::numeric_limits<std::size_t>::max())
                    {
                        slot = boxes_.size();
                        BoneBox box;
                        box.bone = bone;
                        std::copy(vertex.position, vertex.position + 3, box.minimum);
                        std::copy(vertex.position, vertex.position + 3, box.maximum);
                        boxes_.push_back(box);
                    }
                    else
                    {
                        auto& box = boxes_[slot];
                        for(int axis = 0; axis < 3; ++axis)
                        {
                            box.minimum[axis] = std::min(box.minimum[axis], vertex.position[axis]);
                            box.maximum[axis] = std::max(box.maximum[axis], vertex.position[axis]);
                        }
                    }
                }
                if(!range.valid || weightSum <= 0) { range.valid = false; break; }
                range.minimumWeightSum = std::min(range.minimumWeightSum, weightSum);
                range.maximumWeightSum = std::max(range.maximumWeightSum, weightSum);
            }
        }
        if(!range.valid) boxes_.resize(range.first);
        range.count = boxes_.size() - range.first;
        ranges_.push_back(range);
    }
    bones_.resize(boxes_.size());
    for(int axis = 0; axis < 3; ++axis)
    {
        minimum_[axis].resize(boxes_.size());
        maximum_[axis].resize(boxes_.size());
    }
    for(std::size_t index = 0; index < boxes_.size(); ++index)
    {
        bones_[index] = boxes_[index].bone;
        for(int axis = 0; axis < 3; ++axis)
        {
            minimum_[axis][index] = boxes_[index].minimum[axis];
            maximum_[axis][index] = boxes_[index].maximum[axis];
        }
    }
}

void SkinnedBounds::Update(const std::vector<float>& palette, std::vector<MeshBatch>& batches, const float* origin) const
{
    static const auto boneBoxesBounds = Priston::Simd::Active().boneBoxesBounds;
    thread_local std::vector<float> lows[3], highs[3];
    thread_local std::vector<std::uint8_t> fine;
    for(std::size_t index = 0; index < batches.size(); ++index)
    {
        auto& batch = batches[index];
        batch.hasBounds = false;
        if(index >= ranges_.size()) continue;
        const auto& range = ranges_[index];
        if(!range.valid || !range.count || range.firstIndex != batch.firstIndex ||
            range.indexCount != batch.indexCount) continue;
        bool valid = true;
        for(std::size_t i = range.first; i < range.first + range.count && valid; ++i)
            valid = std::size_t(bones_[i]) * kSkinningPaletteFloats + kSkinningPaletteFloats <= palette.size();
        if(valid)
        {
            // The xyz of the shaders' affine bone transform (they replace worldPosition.w with 1), widened for float
            // multiplication, addition and FMA rounding plus one legacy subunit; one box per kernel lane.
            const float *boxMinimum[3], *boxMaximum[3];
            float *low[3], *high[3];
            for(int axis = 0; axis < 3; ++axis)
            {
                boxMinimum[axis] = minimum_[axis].data() + range.first;
                boxMaximum[axis] = maximum_[axis].data() + range.first;
                lows[axis].resize(range.count);
                highs[axis].resize(range.count);
                low[axis] = lows[axis].data();
                high[axis] = highs[axis].data();
            }
            fine.resize(range.count);
            boneBoxesBounds(palette.data(), bones_.data() + range.first, boxMinimum, boxMaximum, range.count, low,
                high, fine.data());
            // In box order, as std::min and std::max keep the first of two equal bounds.
            for(std::size_t box = 0; box < range.count && valid; ++box)
            {
                valid = fine[box] != 0;
                for(int axis = 0; axis < 3 && valid; ++axis)
                {
                    batch.boundsMin[axis] = box == 0 ? low[axis][box] : std::min(batch.boundsMin[axis], low[axis][box]);
                    batch.boundsMax[axis] = box == 0 ? high[axis][box] : std::max(batch.boundsMax[axis], high[axis][box]);
                }
            }
        }
        if(valid)
            for(unsigned axis = 0; axis < 3; ++axis)
            {
                const double sums[] = {batch.boundsMin[axis] * range.minimumWeightSum,
                    batch.boundsMin[axis] * range.maximumWeightSum, batch.boundsMax[axis] * range.minimumWeightSum,
                    batch.boundsMax[axis] * range.maximumWeightSum};
                const double offset = origin ? origin[axis] : 0;
                const double minimum = *std::min_element(std::begin(sums), std::end(sums));
                const double maximum = *std::max_element(std::begin(sums), std::end(sums));
                const double margin = (std::max(std::abs(minimum), std::abs(maximum)) + std::abs(offset)) *
                    (32.0 * std::numeric_limits<float>::epsilon()) + 1.0 / 256.0;
                batch.boundsMin[axis] = static_cast<float>(minimum + offset - margin);
                batch.boundsMax[axis] = static_cast<float>(maximum + offset + margin);
                if(!std::isfinite(batch.boundsMin[axis]) || !std::isfinite(batch.boundsMax[axis])) valid = false;
            }
        batch.hasBounds = valid;
    }
}
}
