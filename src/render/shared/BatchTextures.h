#pragma once

#include "render/scene/RenderMesh.h"
#include "render/shared/AssetTexturePreparation.h"
#include <algorithm>
#include <memory>
#include <vector>
#include <type_traits>

namespace Priston::Render
{
// Resolves legacy material animation once and uploads only pending/changed slots.
// A zero budget completes the initial upload; otherwise the budget counts textures.
// Asset textures still being prepared leave their slot empty until the cache
// completes the ticket returned through loadAsset's last argument.
template <class Handle> class BatchTextureResources
{
  public:
    const std::vector<BatchTextureSet<Handle>> &Textures() const
    {
        return textures_;
    }
    void Clear()
    {
        textures_.clear();
        resolved_.clear();
        assetResolved_.clear();
        animated_.clear();
        pendingAssets_.clear();
        cursor_ = 0;
    }

    template <class Load, class LoadAsset = std::nullptr_t>
    void Update(const std::vector<MeshBatch> &batches, DWORD time, bool initialize, bool canLoad, Load &&load,
                std::size_t budget = 0, LoadAsset loadAsset = nullptr)
    {
        if (initialize || textures_.size() != batches.size())
        {
            textures_.assign(batches.size(), {});
            resolved_.assign(batches.size(), {});
            assetResolved_.assign(batches.size(), {});
            animated_.clear();
            pendingAssets_.clear();
            cursor_ = 0;
            for (std::size_t i = 0; i < batches.size(); ++i)
            {
                for (unsigned int stage = 0;
                     stage < batches[i].descriptor.textureCount && stage < kMaxMaterialTextureStages; ++stage)
                {
                    resolved_[i].stages[stage] = ResolveBatchTexture(batches[i], time, stage);
                    assetResolved_[i].stages[stage] = ResolveAssetBatchTexture(batches[i], time, stage);
                }
                if (batches[i].descriptor.animatedTexture)
                    animated_.push_back(i);
            }
        }
        if (!canLoad)
            return;
        pendingAssets_.erase(std::remove_if(pendingAssets_.begin(), pendingAssets_.end(), [&](const PendingAsset &pending) {
            if (!pending.ticket->done) return false;
            textures_[pending.batch].stages[pending.stage] = pending.ticket->handle;
            return true;
        }), pendingAssets_.end());

        const std::size_t slots = batches.size() * kMaxMaterialTextureStages;
        const std::size_t limit = budget ? budget : slots;
        for (std::size_t loaded = 0; cursor_ < slots && loaded < limit; ++cursor_)
        {
            const std::size_t batch = cursor_ / kMaxMaterialTextureStages;
            const std::size_t stage = cursor_ % kMaxMaterialTextureStages;
            const auto *texture = resolved_[batch].stages[stage];
            if (texture)
            {
                textures_[batch].stages[stage] = load(texture);
                ++loaded;
            }
            else if (const auto *assetTexture = assetResolved_[batch].stages[stage])
            {
                if constexpr (!std::is_same_v<LoadAsset, std::nullptr_t>)
                    textures_[batch].stages[stage] = LoadAssetSlot(loadAsset, batches, batch, static_cast<unsigned>(stage), assetTexture);
                else
                    throw smLib3d::Error("Native asset texture upload callback is required");
                ++loaded;
            }
        }
        for (const std::size_t batch : animated_)
        {
            if (batches[batch].asset)
            {
                const auto *texture = ResolveAssetBatchTexture(batches[batch], time, 0);
                if (texture != assetResolved_[batch].stages[0])
                {
                    assetResolved_[batch].stages[0] = texture;
                    if constexpr (!std::is_same_v<LoadAsset, std::nullptr_t>)
                        textures_[batch].stages[0] = LoadAssetSlot(loadAsset, batches, batch, 0, texture);
                }
                continue;
            }
            const auto *texture = ResolveBatchTexture(batches[batch], time, 0);
            if (texture != resolved_[batch].stages[0])
            {
                resolved_[batch].stages[0] = texture;
                textures_[batch].stages[0] = texture ? load(texture) : Handle{};
            }
        }
    }

  private:
    struct PendingAsset
    {
        std::size_t batch = 0;
        unsigned stage = 0;
        std::shared_ptr<const AssetTextureTicket<Handle>> ticket;
    };

    template <class LoadAsset>
    Handle LoadAssetSlot(LoadAsset &loadAsset, const std::vector<MeshBatch> &batches, std::size_t batch, unsigned stage,
                         const smLib3d::Texture *texture)
    {
        pendingAssets_.erase(std::remove_if(pendingAssets_.begin(), pendingAssets_.end(), [&](const PendingAsset &pending) {
            return pending.batch == batch && pending.stage == stage;
        }), pendingAssets_.end());
        if (!texture) return Handle{};
        std::shared_ptr<const AssetTextureTicket<Handle>> ticket;
        const Handle handle = loadAsset(batches[batch], stage, *texture, &ticket);
        if (!ticket) return handle;
        pendingAssets_.push_back({batch, stage, std::move(ticket)});
        // An animation keeps showing its previous frame until the next is resident.
        return textures_[batch].stages[stage];
    }

    std::vector<BatchTextureSet<Handle>> textures_;
    std::vector<ResolvedBatchTextureSet> resolved_;
    std::vector<BatchTextureSet<const smLib3d::Texture *>> assetResolved_;
    std::vector<std::size_t> animated_;
    std::vector<PendingAsset> pendingAssets_;
    std::size_t cursor_ = 0;
};
} // namespace Priston::Render
