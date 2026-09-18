#pragma once

#include "render/passes/ShadowMaterialPolicy.h"
#include "render/scene/ClipVolume.h"
#include "render/scene/ShadowBatchState.h"
#include <algorithm>

namespace Priston::Render
{
inline constexpr float kShadowAlphaReference = 60.0f / 255.0f;
// Culling, alpha selection and contiguous opaque ranges must agree across APIs.
// Prepare and Draw perform only the backend's GPU work and propagate failures.
template <class Handle, class Prepare, class Draw>
bool ReplayShadowBatches(const std::vector<ShadowBatchState> &batches,
                         const std::vector<BatchTextureSet<Handle>> *textures, const StageShaderConstants &constants,
                         DrawStatistics &statistics, bool skinned, Prepare &&prepare, Draw &&draw)
{
    const ClipVolume clip(constants.worldViewProjection, true);
    unsigned int opaqueFirst = 0, opaqueCount = 0;
    bool prepared = false;
    auto submit = [&](unsigned int first, unsigned int count, const StageShaderConstants &state, Handle texture) {
        if (!draw(first, count, state, texture))
            return false;
        ++statistics.shadowDraws;
        statistics.shadowTriangles += count / 3;
        return true;
    };
    auto flush = [&] {
        if (!opaqueCount)
            return true;
        auto state = constants;
        state.alphaRef = 0.0f;
        if (!submit(opaqueFirst, opaqueCount, state, Handle{}))
            return false;
        opaqueCount = 0;
        return true;
    };
    for (std::size_t i = 0; i < batches.size(); ++i)
    {
        const auto &shadow = batches[i];
        const auto &batch = shadow.geometry;
        if (!batch.indexCount || !BatchCastsDirectionalShadow(batch))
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
        if (!shadow.alphaTest)
        {
            if (opaqueCount && opaqueFirst + opaqueCount != batch.firstIndex && !flush())
                return false;
            if (!opaqueCount)
                opaqueFirst = batch.firstIndex;
            opaqueCount += batch.indexCount;
            continue;
        }
        if (!flush())
            return false;
        const Handle alpha = texture->stages[shadow.alphaStage];
        if (!alpha)
            continue;
        auto state = constants;
        state.alphaRef = std::max(constants.alphaRef, kShadowAlphaReference);
        state.textureStages[0][0] = shadow.uvOffset[0];
        state.textureStages[0][1] = shadow.uvOffset[1];
        if (!submit(batch.firstIndex, batch.indexCount, state, alpha))
            return false;
    }
    return flush();
}
} // namespace Priston::Render
