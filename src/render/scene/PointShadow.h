#pragma once

#include "render/scene/RenderMesh.h"
#include <algorithm>
#include <cmath>

namespace Priston::Render
{
constexpr unsigned int kPointShadowFaceCount = 6;
constexpr unsigned int kPointShadowUpdatesPerFrame = 4;
constexpr int kPointShadowResolution = 512;
constexpr float kPointShadowNearPlane = 4.0f;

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
    const float intensity = std::max({light.color[0], light.color[1], light.color[2]});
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
// +X,-X,+Y,-Y,+Z,-Z. Each light owns a layer of 3x2 atlas cells.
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
