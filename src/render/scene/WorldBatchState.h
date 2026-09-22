#pragma once

#include "render/scene/RenderMesh.h"

namespace Priston::Render
{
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
};

WorldBatchState CaptureWorldBatchState(const MeshBatch& batch, DWORD renderTime);
}
