#pragma once

#include "render/scene/RenderMesh.h"
#include <vector>

namespace Priston::Render
{
// Resolves legacy material animation once and uploads only pending/changed slots.
// A zero budget completes the initial upload; otherwise the budget counts textures.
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
        animated_.clear();
        cursor_ = 0;
    }

    template <class Load>
    void Update(const std::vector<MeshBatch> &batches, DWORD time, bool initialize, bool canLoad, Load &&load,
                std::size_t budget = 0)
    {
        if (initialize || textures_.size() != batches.size())
        {
            textures_.assign(batches.size(), {});
            resolved_.assign(batches.size(), {});
            animated_.clear();
            cursor_ = 0;
            for (std::size_t i = 0; i < batches.size(); ++i)
            {
                for (unsigned int stage = 0;
                     stage < batches[i].descriptor.textureCount && stage < kMaxMaterialTextureStages; ++stage)
                    resolved_[i].stages[stage] = ResolveBatchTexture(batches[i], time, stage);
                if (batches[i].descriptor.animatedTexture)
                    animated_.push_back(i);
            }
        }
        if (!canLoad)
            return;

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
        }
        for (const std::size_t batch : animated_)
        {
            const auto *texture = ResolveBatchTexture(batches[batch], time, 0);
            if (texture != resolved_[batch].stages[0])
            {
                resolved_[batch].stages[0] = texture;
                textures_[batch].stages[0] = texture ? load(texture) : Handle{};
            }
        }
    }

  private:
    std::vector<BatchTextureSet<Handle>> textures_;
    std::vector<ResolvedBatchTextureSet> resolved_;
    std::vector<std::size_t> animated_;
    std::size_t cursor_ = 0;
};
} // namespace Priston::Render
