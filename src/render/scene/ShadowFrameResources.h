#pragma once

#include <deque>
#include <memory>
#include <vector>
#include <optional>

#include "render/backends/BackendTypes.h"
#include "render/scene/ShadowBatchState.h"

namespace Priston::Render
{
// Owns exactly the resources read by shadow replay, never game/cache objects.
// Storage grows to the frame high-water mark and reuses CPU vector capacities.
// Capture, replay and Clear run on the render thread with its device/context
// alive. Clear releases leases after replay, on an aborted frame and at shutdown.
class ShadowFrameResources
{
public:
    struct Snapshot
    {
        ModernMesh mesh;
        std::shared_ptr<const ModernSkinnedGeometry> skinnedGeometry;
        std::vector<ShadowBatchState> batches;
        std::vector<ShadowBatchGroup> groups;
        std::vector<ModernBatchTextureSet> textures;
        std::vector<std::shared_ptr<const ModernTextureResource>> texturePins;

        void Clear();
    };

    std::size_t Capture(const ModernStageResources& resource, ModernTextureCache& cache, DWORD time);
    std::size_t Capture(const ModernActorResources& resource, ModernTextureCache& cache, DWORD time,
        std::optional<BlendMode> blend = {});
    const Snapshot& Get(std::size_t index) const;
    void Clear();
    std::size_t Size() const { return used_; }

private:
    Snapshot& Next();
    void CaptureBatches(Snapshot& snapshot, const std::vector<MeshBatch>& batches,
        const std::vector<ModernBatchTextureSet>& textures, ModernTextureCache& cache, DWORD time);
    std::deque<Snapshot> snapshots_;
    std::size_t used_ = 0;
};
}
