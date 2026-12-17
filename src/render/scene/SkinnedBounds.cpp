#include "render/scene/SkinnedBounds.h"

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
}

void SkinnedBounds::Update(const std::vector<float>& palette, std::vector<MeshBatch>& batches, const float* origin) const
{
    for(std::size_t index = 0; index < batches.size(); ++index)
    {
        auto& batch = batches[index];
        batch.hasBounds = false;
        if(index >= ranges_.size()) continue;
        const auto& range = ranges_[index];
        if(!range.valid || !range.count || range.firstIndex != batch.firstIndex ||
            range.indexCount != batch.indexCount) continue;
        bool valid = true;
        for(std::size_t i = range.first; i < range.first + range.count; ++i)
        {
            const auto& box = boxes_[i];
            const std::size_t offset = std::size_t(box.bone) * kSkinningPaletteFloats;
            if(offset + kSkinningPaletteFloats > palette.size()) { valid = false; break; }
            const float* matrix = palette.data() + offset;
            // Match xyz of the GLSL/HLSL affine bone transform. The shaders
            // explicitly replace worldPosition.w with 1 before projection.
            for(int axis = 0; axis < 3; ++axis)
            {
                double minimum = matrix[axis * 4 + 3], maximum = minimum;
                double magnitude = std::abs(minimum);
                for(int component = 0; component < 3; ++component)
                {
                    const double coefficient = matrix[axis * 4 + component];
                    const double a = coefficient * box.minimum[component];
                    const double b = coefficient * box.maximum[component];
                    minimum += std::min(a, b);
                    maximum += std::max(a, b);
                    magnitude += std::max(std::abs(a), std::abs(b));
                }
                // Allow float multiplication/addition/FMA rounding, including
                // cancellation at large coordinates, plus one legacy subunit.
                const double margin = magnitude * (32.0 * std::numeric_limits<float>::epsilon()) + 1.0 / 256.0;
                const float low = static_cast<float>(minimum - margin);
                const float high = static_cast<float>(maximum + margin);
                if(!std::isfinite(low) || !std::isfinite(high) || low > high)
                { valid = false; break; }
                batch.boundsMin[axis] = i == range.first ? low : std::min(batch.boundsMin[axis], low);
                batch.boundsMax[axis] = i == range.first ? high : std::max(batch.boundsMax[axis], high);
            }
            if(!valid) break;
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
