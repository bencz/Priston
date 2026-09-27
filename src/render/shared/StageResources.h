#pragma once

#include "core/diagnostics/Log.h"
#include "render/shared/BatchTextures.h"
#include <cstdint>

namespace Priston::Render
{
template <class Backend> class StageResources
{
  public:
    using Device = typename Backend::Device;
    using Context = typename Backend::Context;
    using TextureCache = typename Backend::TextureCache;
    using MeshType = typename Backend::Mesh;

    const MeshType &Mesh() const
    {
        return mesh_;
    }
    const auto &BatchTextures() const
    {
        return textures_.Textures();
    }
    // Unique per upload; zero while empty.
    std::uint64_t Revision() const
    {
        return revision_;
    }

    void Shutdown()
    {
        if (textureOwner_)
            textureOwner_->ReleaseOwner(this);
        textureOwner_ = nullptr;
        mesh_.Shutdown();
        textures_.Clear();
        revision_ = 0;
    }

    bool Upload(Device *device, Context *context, const StageMesh &stageMesh, TextureCache *cache)
    {
        Shutdown();
        if (!device || !context || stageMesh.Empty() || !mesh_.Upload(device, stageMesh))
            return false;
        revision_ = ++nextRevision_;
        UpdateTextures(device, context, cache, 0);

        unsigned int stages = 0, multiTexture = 0, maximum = 0;
        for (const auto &batch : stageMesh.Batches())
        {
            stages += batch.descriptor.textureCount;
            if (batch.descriptor.textureCount > 1)
                ++multiTexture;
            if (batch.descriptor.textureCount > maximum)
                maximum = batch.descriptor.textureCount;
        }
        Log::getInstance()->output(LOG_DEBUG,
                                   "%s stage resources uploaded: vertices=%u indices=%u batches=%u "
                                   "textureStages=%u multiTextureBatches=%u maximumTextureStages=%u",
                                   Backend::Name, static_cast<unsigned int>(stageMesh.Vertices().size()),
                                   static_cast<unsigned int>(stageMesh.Indices().size()),
                                   static_cast<unsigned int>(stageMesh.Batches().size()), stages, multiTexture,
                                   maximum);
        return true;
    }

    // Same vertices and batch order with extended indices; the revision stays, so
    // caches keyed on the stage's base geometry remain valid.
    bool UpdateIndices(Device *device, const StageMesh &stageMesh)
    {
        return device && !mesh_.Empty() && mesh_.ReplaceIndices(device, stageMesh);
    }

    bool UpdateTextures(Device *device, Context *context, TextureCache *cache, DWORD time, bool loadAllPending = false)
    {
        textureOwner_ = cache;
        if (!device || !context || mesh_.Empty())
            return false;
        textures_.Update(
            mesh_.Batches(), time, false, cache != nullptr,
            [&](const Priston::Render::TextureReference *texture) { return Backend::LoadTexture(device, context, cache, texture, this); },
            loadAllPending ? 0 : Backend::StageUploadBudget,
            [&](const MeshBatch &batch, unsigned stage, const smLib3d::Texture &texture, auto *pending) {
                return cache->LoadAsset(device, context, texture, *batch.assetDirectory,
                    ResolveAssetTextureUsage(batch, stage), this, pending);
            });
        return true;
    }

  private:
    inline static std::uint64_t nextRevision_ = 0;
    std::uint64_t revision_ = 0;
    TextureCache *textureOwner_ = nullptr;
    MeshType mesh_;
    BatchTextureResources<typename Backend::TextureHandle> textures_;
};
} // namespace Priston::Render
