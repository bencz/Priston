#pragma once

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

private:
    struct Plane
    {
        float offset;
        float coefficients[3];
        bool selectMaximum[3];
    };
    Plane planes_[6];
};
}
