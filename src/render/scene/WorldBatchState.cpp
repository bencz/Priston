#include "render/scene/WorldBatchState.h"

#include <algorithm>

namespace Priston::Render
{
WorldBatchState CaptureWorldBatchState(const MeshBatch& batch, DWORD renderTime)
{
    WorldBatchState state = {};
    state.geometry = batch;
    state.geometry.legacyMaterial = nullptr;

    const unsigned int textureCount =
        std::min(batch.descriptor.textureCount, kMaxMaterialTextureStages);
    for(unsigned int stage = 0; stage < textureCount; ++stage)
    {
        state.texturePresent[stage] = ResolveBatchTexture(batch, renderTime, stage) != nullptr ||
            ResolveAssetBatchTexture(batch, renderTime, stage) != nullptr;
        BatchTextureOffset(batch, stage, renderTime,
            &state.uvOffset[stage][0], &state.uvOffset[stage][1]);
    }
    state.baseTextureCount = BatchBaseTextureStageCount(batch);
    state.opacityStage = BatchSecondaryOpacityStage(batch);
    state.alphaTest = BatchUsesAlphaTest(batch, ResolveBatchTexture(batch, renderTime, 0), renderTime);
    return state;
}
}
