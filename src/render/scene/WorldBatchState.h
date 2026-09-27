#pragma once

#include "render/scene/RenderMesh.h"

namespace Priston::Render
{
// One index range of a batch and its LOD cross-fade dither (lodParameters.x).
struct LodDraw
{
    unsigned int firstIndex = 0;
    unsigned int indexCount = 0;
    float dither = 0.0f;
};

// Material state resolved while the legacy material is live. This is the
// world-pass counterpart to ShadowBatchState and contains no legacy pointers.
struct WorldBatchState
{
    MeshBatch geometry;
    bool texturePresent[kMaxMaterialTextureStages] = {};
    unsigned int baseTextureCount = 0;
    int opacityStage = -1;
    bool alphaTest = false;
    bool equipmentOverlay = false;
    float uvOffset[kMaxMaterialTextureStages][2] = {};
    // Selected level ranges; none draws geometry's base range undithered.
    LodDraw lodDraws[2] = {};
    unsigned int lodDrawCount = 0;
};

// Base range when no level was selected; the replay draws every returned range.
inline unsigned int WorldBatchDraws(const WorldBatchState &state, LodDraw draws[2])
{
    if(!state.lodDrawCount)
    {
        draws[0] = {state.geometry.firstIndex, state.geometry.indexCount, 0.0f};
        return 1;
    }
    draws[0] = state.lodDraws[0];
    draws[1] = state.lodDraws[1];
    return state.lodDrawCount;
}

WorldBatchState CaptureWorldBatchState(const MeshBatch& batch, DWORD renderTime);
}
