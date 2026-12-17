#pragma once

#include "render/passes/ShadowMaterialPolicy.h"
#include "render/scene/ClipVolume.h"
#include "render/scene/ShadowBatchState.h"
#include "render/shared/WorldMaterialStages.h"
#include <algorithm>
#include <type_traits>

namespace Priston::Render
{
inline constexpr float kShadowAlphaReference = 60.0f / 255.0f;
// Culling, alpha selection and contiguous compatible ranges agree across APIs.
// Prepare and Draw perform only the backend's GPU work and propagate failures.
// A Draw that also takes the range's CullMode receives, for a cameraView
// replay, no range that mixes face culling; one that also takes the base image
// receives it, and for a colorTextures replay no range mixes base images.
template <class Handle, class Prepare, class Draw, class NativePrepare = std::nullptr_t>
bool ReplayShadowBatches(const std::vector<ShadowBatchState> &batches,
                         const std::vector<BatchTextureSet<Handle>> *textures, const StageShaderConstants &constants,
                         DrawStatistics &statistics, bool skinned, Prepare &&prepare, Draw &&draw,
                         NativePrepare nativePrepare = nullptr,
                         const std::vector<ShadowBatchGroup>* groups = nullptr,
                         ShadowBatchFilter filter = ShadowBatchFilter::All,
                         const ShadowCascadeReplay* cascadeReplay = nullptr)
{
    const ClipVolume clip(constants.worldViewProjection, true);
    thread_local std::vector<std::uint8_t> visible;
    clip.IntersectsAll(batches, [](const ShadowBatchState &state) -> const MeshBatch & { return state.geometry; }, visible);
    const auto* groupData = groups && groups->size() ==
        (batches.size() + kShadowBatchGroupSize - 1) / kShadowBatchGroupSize ? groups->data() : nullptr;
    unsigned int pendingFirst = 0, pendingCount = 0;
    StageShaderConstants pendingState = constants;
    Handle pendingTexture{}, pendingBase{};
    constexpr bool colorAware = std::is_invocable_v<Draw &, unsigned int, unsigned int, const StageShaderConstants &,
        Handle, CullMode, Handle>;
    constexpr bool cullAware = colorAware ||
        std::is_invocable_v<Draw &, unsigned int, unsigned int, const StageShaderConstants &, Handle, CullMode>;
    const bool splitColor = colorAware && cascadeReplay && cascadeReplay->colorTextures;
    const bool splitCull = cullAware && cascadeReplay && cascadeReplay->cameraView;
    CullMode pendingCull = CullMode::None;
    bool prepared = false;
    auto submit = [&](unsigned int first, unsigned int count, const StageShaderConstants &state, Handle texture,
                      CullMode cull, Handle base) {
        bool drawn;
        if constexpr (colorAware)
            drawn = draw(first, count, state, texture, cull, base);
        else if constexpr (cullAware)
            drawn = draw(first, count, state, texture, cull);
        else
            drawn = draw(first, count, state, texture);
        if (!drawn)
            return false;
        ++statistics.shadowDraws;
        statistics.shadowTriangles += count / 3;
        return true;
    };
    auto flush = [&] {
        if (!pendingCount)
            return true;
        if (!submit(pendingFirst, pendingCount, pendingState, pendingTexture, pendingCull, pendingBase))
            return false;
        pendingCount = 0;
        return true;
    };
    for (std::size_t i = 0; i < batches.size(); ++i)
    {
        if(groupData && i % kShadowBatchGroupSize == 0)
        {
            const auto& group = groupData[i / kShadowBatchGroupSize];
            if(group.hasBounds && (!clip.Intersects(group.minimum, group.maximum) ||
                (cascadeReplay && cascadeReplay->Excludes(group.minimum, group.maximum))))
            {
                i += std::min(kShadowBatchGroupSize, batches.size() - i) - 1;
                continue;
            }
        }
        const auto &shadow = batches[i];
        const auto &batch = shadow.geometry;
        if (filter != ShadowBatchFilter::All && shadow.timeVariant != (filter == ShadowBatchFilter::TimeVariant))
            continue;
        if (!batch.indexCount || !BatchCastsShadow(batch))
            continue;
        const bool viewRange = cascadeReplay && cascadeReplay->viewLod && shadow.viewIndexCount;
        const unsigned int firstIndex = viewRange ? shadow.viewFirstIndex : batch.firstIndex;
        const unsigned int indexCount = viewRange ? shadow.viewIndexCount : batch.indexCount;
        if (cascadeReplay && cascadeReplay->Excludes(batch))
            continue;
        if (!skinned && !visible[i])
            continue;
        const auto *texture = textures && i < textures->size() ? &(*textures)[i] : nullptr;
        if(batch.asset && batch.descriptor.shadingModel != ShadingModel::Priston)
        {
            if(!visible[i]) continue;
            const bool mask = batch.descriptor.alphaMode == static_cast<unsigned>(smLib3d::AlphaMode::Mask);
            const bool base = batch.descriptor.textureBindingIndex[0] >= 0;
            if(mask && base && (!texture || !texture->stages[0])) continue;
            if(!flush()) return false;
            if(!prepared)
            {
                if(!prepare()) return false;
                prepared = true;
            }
            auto state = constants;
            ConfigureMaterialConstants(batch.descriptor, &state);
            state.surfaceMotion[0] = static_cast<float>(batch.descriptor.displacement);
            state.alphaRef = mask ? batch.descriptor.alphaCutoff : 0.0f;
            state.textureStages[0][2] = base ? 1.0f : 0.0f;
            if constexpr(std::is_same_v<NativePrepare, std::nullptr_t>)
                throw smLib3d::Error("Native shadow material requires backend bindings");
            else if(!nativePrepare(batch.descriptor, texture)) return false;
            if(!submit(firstIndex, indexCount, state, mask && base ? texture->stages[0] : Handle{},
                batch.descriptor.cullMode, base && texture ? texture->stages[0] : Handle{}))
                return false;
            continue;
        }
        if (!shadow.hasBaseTexture || !texture || !texture->stages[0])
            continue;
        if (skinned)
        {
            ++statistics.skinnedShadowTested;
            if (!visible[i])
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
        const float displacement = static_cast<float>(batch.descriptor.displacement);
        const Handle base = splitColor ? texture->stages[0] : Handle{};
        const bool offsetUv = shadow.alphaTest || splitColor;
        const bool sameState = pendingState.alphaRef == alphaRef && pendingTexture == alpha &&
            pendingState.surfaceMotion[0] == displacement &&
            (!splitCull || pendingCull == batch.descriptor.cullMode) && pendingBase == base &&
            (!offsetUv || (pendingState.textureStages[0][0] == shadow.uvOffset[0] &&
                           pendingState.textureStages[0][1] == shadow.uvOffset[1]));
        // Color material and spatial-cell boundaries need not split a depth
        // draw. Never bridge an index gap, change cutout state, or reorder work.
        if (pendingCount && (pendingFirst + pendingCount != firstIndex || !sameState) && !flush())
            return false;
        if (!pendingCount)
        {
            pendingFirst = firstIndex;
            pendingState.alphaRef = alphaRef;
            pendingState.materialParameters[0] = 0;
            pendingState.surfaceMotion[0] = displacement;
            pendingState.textureStages[0][0] = offsetUv ? shadow.uvOffset[0] : constants.textureStages[0][0];
            pendingState.textureStages[0][1] = offsetUv ? shadow.uvOffset[1] : constants.textureStages[0][1];
            pendingTexture = alpha;
            pendingBase = base;
            pendingCull = batch.descriptor.cullMode;
        }
        pendingCount += indexCount;
    }
    return flush();
}
} // namespace Priston::Render
