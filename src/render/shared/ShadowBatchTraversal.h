#pragma once

#include "render/passes/ShadowMaterialPolicy.h"
#include "render/scene/ClipVolume.h"
#include "render/scene/ShadowBatchState.h"
#include <algorithm>

namespace Priston::Render
{
inline constexpr float kShadowAlphaReference = 60.0f / 255.0f;
// Culling, alpha selection and contiguous compatible ranges agree across APIs.
// Prepare and Draw perform only the backend's GPU work and propagate failures.
template <class Handle, class Prepare, class Draw>
bool ReplayShadowBatches(const std::vector<ShadowBatchState> &batches,
                         const std::vector<BatchTextureSet<Handle>> *textures, const StageShaderConstants &constants,
                         DrawStatistics &statistics, bool skinned, Prepare &&prepare, Draw &&draw)
{
    const ClipVolume clip(constants.worldViewProjection, true);
    unsigned int pendingFirst = 0, pendingCount = 0;
    StageShaderConstants pendingState = constants;
    Handle pendingTexture{};
    bool prepared = false;
    auto submit = [&](unsigned int first, unsigned int count, const StageShaderConstants &state, Handle texture) {
        if (!draw(first, count, state, texture))
            return false;
        ++statistics.shadowDraws;
        statistics.shadowTriangles += count / 3;
        return true;
    };
    auto flush = [&] {
        if (!pendingCount)
            return true;
        if (!submit(pendingFirst, pendingCount, pendingState, pendingTexture))
            return false;
        pendingCount = 0;
        return true;
    };
    for (std::size_t i = 0; i < batches.size(); ++i)
    {
        const auto &shadow = batches[i];
        const auto &batch = shadow.geometry;
        if (!batch.indexCount || !BatchCastsShadow(batch))
            continue;
        if (!skinned && !clip.Intersects(batch))
            continue;
        const auto *texture = textures && i < textures->size() ? &(*textures)[i] : nullptr;
        if (!shadow.hasBaseTexture || !texture || !texture->stages[0])
            continue;
        if (skinned)
        {
            ++statistics.skinnedShadowTested;
            if (!clip.Intersects(batch))
            {
                ++statistics.skinnedShadowRejected;
                continue;
            }
            if (shadow.alphaTest && !texture->stages[shadow.alphaStage])
                continue;
        }
        if (!prepared)
        {
            if (!prepare())
                return false;
            prepared = true;
        }
        const Handle alpha = shadow.alphaTest ? texture->stages[shadow.alphaStage] : Handle{};
        if (shadow.alphaTest && !alpha)
            continue;
        const float alphaRef = shadow.alphaTest ? std::max(constants.alphaRef, kShadowAlphaReference) : 0.0f;
        const bool sameState = pendingState.alphaRef == alphaRef && pendingTexture == alpha &&
            (!shadow.alphaTest || (pendingState.textureStages[0][0] == shadow.uvOffset[0] &&
                                  pendingState.textureStages[0][1] == shadow.uvOffset[1]));
        // Color material and spatial-cell boundaries need not split a depth
        // draw. Never bridge an index gap, change cutout state, or reorder work.
        if (pendingCount && (pendingFirst + pendingCount != batch.firstIndex || !sameState) && !flush())
            return false;
        if (!pendingCount)
        {
            pendingFirst = batch.firstIndex;
            pendingState.alphaRef = alphaRef;
            pendingState.textureStages[0][0] = shadow.alphaTest ? shadow.uvOffset[0] : constants.textureStages[0][0];
            pendingState.textureStages[0][1] = shadow.alphaTest ? shadow.uvOffset[1] : constants.textureStages[0][1];
            pendingTexture = alpha;
        }
        pendingCount += batch.indexCount;
    }
    return flush();
}
} // namespace Priston::Render
