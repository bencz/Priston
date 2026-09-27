#include "render/scene/ShadowFrameResources.h"
#include "render/scene/MeshLod.h"

#include <cassert>
#include <utility>

namespace Priston::Render
{
void ShadowFrameResources::Snapshot::Clear()
{
    mesh.Shutdown();
    skinnedGeometry.reset();
    batches.clear();
    groups.clear();
    textures.clear();
    texturePins.clear();
}

void ShadowFrameResources::Clear()
{
    for(std::size_t index = 0; index < used_; ++index)
        snapshots_[index].Clear();
    used_ = 0;
}

ShadowFrameResources::Snapshot& ShadowFrameResources::Next()
{
    if(used_ == snapshots_.size())
        snapshots_.emplace_back();
    return snapshots_[used_++];
}

const ShadowFrameResources::Snapshot& ShadowFrameResources::Get(std::size_t index) const
{
    assert(index < used_);
    return snapshots_[index];
}

void ShadowFrameResources::CaptureBatches(Snapshot& snapshot,
    const std::vector<MeshBatch>& batches, const std::vector<ModernBatchTextureSet>& textures,
    ModernTextureCache& cache, DWORD time)
{
    snapshot.batches.reserve(batches.size());
    snapshot.textures.resize(batches.size());
    snapshot.texturePins.reserve(batches.size() * 2);
    // Small submissions keep the direct traversal. Build groups in this same
    // capture pass; vectors retain capacity through replay and frame reset.
    const bool groupBounds = batches.size() >= kShadowBatchGroupSize;
    if(groupBounds)
        snapshot.groups.reserve((batches.size() + kShadowBatchGroupSize - 1) / kShadowBatchGroupSize);
    for(std::size_t index = 0; index < batches.size(); ++index)
    {
        if(groupBounds)
        {
            if(index % kShadowBatchGroupSize == 0) snapshot.groups.emplace_back();
            snapshot.groups.back().Include(batches[index]);
        }
        const auto state = CaptureShadowBatchState(batches[index], time);
        snapshot.batches.push_back(state);
        auto& captured = snapshot.textures[index];
        captured = {};
        if(index >= textures.size())
            continue;
        // Shadow shaders sample at most the base/secondary alpha texture. A pin
        // survives eviction/reload; unknown handles are never queued for replay.
        const auto pin = [&](unsigned int stage)
        {
            auto lease = cache.Pin(textures[index].stages[stage]);
            if(lease)
            {
                captured.stages[stage] = textures[index].stages[stage];
                snapshot.texturePins.push_back(std::move(lease));
            }
        };
        pin(0);
        if(state.alphaTest && state.alphaStage != 0)
            pin(state.alphaStage);
    }
}

std::size_t ShadowFrameResources::Capture(const ModernStageResources& resource,
    ModernTextureCache& cache, DWORD time, const BatchLodState* lod)
{
    auto& snapshot = Next();
    resource.Mesh().CaptureSnapshotInto(snapshot.mesh);
    CaptureBatches(snapshot, resource.Mesh().Batches(), resource.BatchTextures(), cache, time);
    ApplyViewRanges(snapshot, lod);
    return used_ - 1;
}

std::size_t ShadowFrameResources::Capture(const ModernActorResources& resource,
    ModernTextureCache& cache, DWORD time, std::optional<BlendMode> blend, const BatchLodState* lod)
{
    auto& snapshot = Next();
    if(resource.IsSkinned())
        snapshot.skinnedGeometry = resource.CaptureSkinnedGeometry();
    else
        resource.Mesh().CaptureSnapshotInto(snapshot.mesh);
    CaptureBatches(snapshot, resource.IsSkinned() ? resource.SkinnedBatches() : resource.Mesh().Batches(),
        resource.BatchTextures(), cache, time);
    if(blend)
        for(auto& batch : snapshot.batches) batch.geometry.descriptor.blendMode = *blend;
    ApplyViewRanges(snapshot, lod);
    return used_ - 1;
}

void ShadowFrameResources::ApplyViewRanges(Snapshot& snapshot, const BatchLodState* lod)
{
    if(!lod)
        return;
    for(std::size_t index = 0; index < snapshot.batches.size(); ++index)
    {
        auto& batch = snapshot.batches[index];
        if(!lod->ShadowRange(index, &batch.viewFirstIndex, &batch.viewIndexCount))
            batch.viewFirstIndex = batch.viewIndexCount = 0;
    }
}
}
