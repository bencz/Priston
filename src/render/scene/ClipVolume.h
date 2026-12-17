#pragma once

#include "core/simd/SimdKernels.h"
#include "render/scene/RenderMesh.h"

#include <cstdint>
#include <vector>

namespace Priston::Render
{
struct MeshBatch;

// Six unnormalized clip planes prepared from a single draw matrix. Preserve the
// original support-vertex calculation and tolerance; normalizing or changing to
// center/extents arithmetic can change rejection at the clipping boundary.
class ClipVolume
{
public:
    ClipVolume(const float* matrix, bool zeroToOneDepth);
    bool Intersects(const MeshBatch& batch) const;
    bool Intersects(const float minimum[3], const float maximum[3]) const;
    // Intersects for every item's geometry at once, one SIMD lane per box: visible[i] is 1 when items[i]'s batch
    // intersects (or has no bounds), else 0.
    template <class Items, class Geometry>
    void IntersectsAll(const Items &items, Geometry &&geometry, std::vector<std::uint8_t> &visible) const
    {
        const std::size_t count = items.size();
        thread_local std::vector<float> bounds;
        bounds.resize(count * 6);
        float *axes[6];
        for(int axis = 0; axis < 6; ++axis)
            axes[axis] = bounds.data() + axis * count;
        for(std::size_t index = 0; index < count; ++index)
        {
            const MeshBatch &batch = geometry(items[index]);
            for(int axis = 0; axis < 3; ++axis)
            {
                axes[axis][index] = batch.boundsMin[axis];
                axes[axis + 3][index] = batch.boundsMax[axis];
            }
        }
        visible.resize(count);
        IntersectsAll(axes, count, visible.data());
        for(std::size_t index = 0; index < count; ++index)
            if(!geometry(items[index]).hasBounds)
                visible[index] = 1;
    }
    void IntersectsAll(const float *const *bounds, std::size_t count, std::uint8_t *visible) const;

private:
    Simd::PlaneSet6 planes_{};
};
}
