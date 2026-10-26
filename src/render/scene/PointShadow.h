#pragma once

#include "render/scene/RenderMesh.h"
#include "render/shared/PointLightFalloff.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Priston::Render
{
constexpr unsigned int kPointShadowFaceCount = 6;
constexpr int kPointShadowResolution = 512;
// A lamp's own fixture (lantern frame, housing) lies within this distance of
// its light: nearer geometry casts no shadow from that light. Ricarten's
// lanterns enclose the light within 12 units and their frame bars reach 24.
constexpr float kPointShadowNearPlane = 24.0f;

// Array slice of a light's face in the depth array.
constexpr unsigned int PointShadowFaceSlice(unsigned int slot, unsigned int face)
{
    return slot * kPointShadowFaceCount + face;
}

inline std::uint64_t MixShadowKey(std::uint64_t key, std::uint64_t value)
{
    std::uint64_t z = key ^ (value + 0x9e3779b97f4a7c15ull + (key << 6) + (key >> 2));
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}

// Conservative cube-of-influence overlap, matching the six shadow frusta's
// extent. Missing/malformed bounds fail open; object pivots are not geometry.
inline bool PointShadowInfluenceIntersects(const float light[4], const MeshBatch& batch)
{
    if(!batch.hasBounds) return true;
    for(unsigned axis = 0; axis < 3; ++axis)
        if(!std::isfinite(batch.boundsMin[axis]) || !std::isfinite(batch.boundsMax[axis]) ||
            batch.boundsMin[axis] > batch.boundsMax[axis]) return true;
    for(unsigned axis = 0; axis < 3; ++axis)
        if(batch.boundsMin[axis] > light[axis] + light[3] ||
            batch.boundsMax[axis] < light[axis] - light[3]) return false;
    return true;
}

inline bool PointShadowInfluenceIntersects(const float light[4], const float minimum[3], const float maximum[3])
{
    for(unsigned axis = 0; axis < 3; ++axis)
        if(minimum[axis] > light[axis] + light[3] || maximum[axis] < light[axis] - light[3]) return false;
    return true;
}

// World box holding every receiver that samples a face: the shader picks the
// face of the dominant offset axis, and receivers lie within the light range.
inline void PointShadowFaceBounds(const float light[4], unsigned face, float minimum[3], float maximum[3])
{
    for(unsigned axis = 0; axis < 3; ++axis)
    {
        minimum[axis] = light[axis] - light[3];
        maximum[axis] = light[axis] + light[3];
    }
    const unsigned axis = face / 2;
    if(face % 2) maximum[axis] = light[axis];
    else minimum[axis] = light[axis];
}

inline bool SamePointShadowLight(const float* a, const float* b)
{
    return std::equal(a, a + 4, b);
}

// Distance ranks visible sources, but never cuts a visible lamp's shadow off.
// The caller rejects lights whose influence does not intersect the camera view.
inline float PointShadowScore(const RenderPointLight& light, const float focus[3])
{
    if(!light.castsShadow || !focus) return 0.0f;
    for(float v : light.positionRange) if(!std::isfinite(v)) return 0.0f;
    for(float v : light.color) if(!std::isfinite(v)) return 0.0f;
    const float radius = light.positionRange[3];
    if(radius <= kPointShadowNearPlane || radius > 16384.0f) return 0.0f;
    const float intensity = PointLightReferenceStrength(light);
    float distanceSquared = 0.0f;
    for(int axis = 0; axis < 3; ++axis)
    {
        const float delta = light.positionRange[axis] - focus[axis];
        distanceSquared += delta * delta;
    }
    const float reach = std::min(radius + 350.0f, 1600.0f);
    if(!std::isfinite(distanceSquared) || intensity <= 0.0f)
        return 0.0f;
    return intensity / (1.0f + distanceSquared / (reach * reach));
}

// Row-vector, left-handed, 90-degree perspective with depth 0..1. Face order:
// +X,-X,+Y,-Y,+Z,-Z. Each face owns one array slice (PointShadowFaceSlice).
inline bool BuildPointShadowMatrix(float* matrix, const float positionRange[4], unsigned int face)
{
    if(!matrix || !positionRange || face >= kPointShadowFaceCount) return false;
    for(int i = 0; i < 4; ++i) if(!std::isfinite(positionRange[i])) return false;
    const float farPlane = positionRange[3];
    if(farPlane <= kPointShadowNearPlane) return false;
    constexpr float right[6][3] = {{0,0,-1}, {0,0,1}, {1,0,0}, {1,0,0}, {1,0,0}, {-1,0,0}};
    constexpr float up[6][3] = {{0,1,0}, {0,1,0}, {0,0,-1}, {0,0,1}, {0,1,0}, {0,1,0}};
    constexpr float forward[6][3] = {{1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1}};
    std::fill(matrix, matrix + 16, 0.0f);
    const float scale = farPlane / (farPlane - kPointShadowNearPlane);
    float translation[3]{};
    for(int axis = 0; axis < 3; ++axis)
    {
        matrix[axis * 4] = right[face][axis];
        matrix[axis * 4 + 1] = up[face][axis];
        matrix[axis * 4 + 2] = forward[face][axis] * scale;
        matrix[axis * 4 + 3] = forward[face][axis];
        translation[0] -= positionRange[axis] * right[face][axis];
        translation[1] -= positionRange[axis] * up[face][axis];
        translation[2] -= positionRange[axis] * forward[face][axis];
    }
    matrix[12] = translation[0];
    matrix[13] = translation[1];
    matrix[14] = (translation[2] - kPointShadowNearPlane) * scale;
    matrix[15] = translation[2];
    return true;
}
}
