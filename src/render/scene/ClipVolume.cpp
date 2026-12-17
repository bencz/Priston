#include "render/scene/ClipVolume.h"
#include "render/scene/RenderMesh.h"

namespace Priston::Render
{
ClipVolume::ClipVolume(const float* matrix, bool zeroToOneDepth)
{
    for(int index = 0; index < 6; ++index)
    {
        const int axis = index / 2;
        const float sign = (index & 1) ? -1.0f : 1.0f;
        const bool nearZero = zeroToOneDepth && index == 4;
        planes_.offset[index] = nearZero ? matrix[14] : matrix[15] + sign * matrix[12 + axis];
        for(int component = 0; component < 3; ++component)
        {
            const float coefficient = nearZero ? matrix[component * 4 + 2]
                : matrix[component * 4 + 3] + sign * matrix[component * 4 + axis];
            planes_.coefficient[component][index] = coefficient;
            planes_.selectMaximum[component][index] = coefficient >= 0 ? ~0u : 0u;
        }
    }
}

bool ClipVolume::Intersects(const MeshBatch& batch) const
{
    if(!batch.hasBounds)
        return true;
    return Intersects(batch.boundsMin, batch.boundsMax);
}

bool ClipVolume::Intersects(const float minimum[3], const float maximum[3]) const
{
    static const auto intersects = Simd::Active().boxIntersectsPlanes6;
    return intersects(planes_, minimum, maximum);
}

void ClipVolume::IntersectsAll(const float *const *bounds, std::size_t count, std::uint8_t *visible) const
{
    static const auto intersects = Simd::Active().boxesIntersectPlanes6;
    intersects(planes_, bounds, count, visible);
}

// Keep the original one-shot API for callers without a reusable matrix scope.
bool BatchIntersectsClip(const MeshBatch& batch, const float* matrix, bool zeroToOneDepth)
{
    if(!batch.hasBounds)
        return true;
    return ClipVolume(matrix, zeroToOneDepth).Intersects(batch);
}
}
