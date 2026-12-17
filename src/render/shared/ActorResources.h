#pragma once

#include "render/scene/SkinnedBounds.h"
#include "render/shared/BatchTextures.h"
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace Priston::Render
{
// The skinning state an instance's pose last produced in a resource the instances of one model share: a draw whose
// pose, light and scale did not change restores it instead of building the palette and bounds again.
struct ActorInstancePalette
{
    struct Bounds
    {
        bool valid = false;
        float minimum[3] = {}, maximum[3] = {};
    };
    std::uint64_t pose = 0, topology = 0, revision = 0;
    POINT3D light{};
    double scale = 0;
    std::vector<float> palette;
    ActorSkinningParameters parameters;
    std::vector<Bounds> bounds;
};

// Selected geometry, pose uploads, CPU fallback and texture leases have one owner.
// Backend supplies concrete GPU resources; dispatch is resolved at compile time.
template <class Backend> class ActorResources
{
  public:
    using Device = typename Backend::Device;
    using Context = typename Backend::Context;
    using TextureCache = typename Backend::TextureCache;
    using MeshType = typename Backend::Mesh;
    using Geometry = typename Backend::SkinnedGeometry;
    using TextureSet = BatchTextureSet<typename Backend::TextureHandle>;

    ActorResources() = default;
    ActorResources(const ActorResources &) = delete;
    ActorResources &operator=(const ActorResources &) = delete;

    const MeshType &Mesh() const
    {
        return mesh_;
    }
    const std::vector<TextureSet> &BatchTextures() const
    {
        return textures_.Textures();
    }
    bool HasMesh() const
    {
        return !mesh_.Empty() || skinned_;
    }
    bool IsSkinned() const
    {
        return skinned_;
    }
    // Render-thread generation of the successfully uploaded/evaluated pose.
    // Globally distinct within this backend, including resource destruction/reuse.
    std::uint64_t PoseRevision() const { return poseRevision_; }
    std::shared_ptr<const Geometry> CaptureSkinnedGeometry() const
    {
        return skinnedGeometry_;
    }
    auto SkinnedVertexBuffer() const
    {
        return skinnedGeometry_ ? skinnedGeometry_->vertexBuffer : typename Backend::BufferHandle{};
    }
    auto SkinnedIndexBuffer() const
    {
        return skinnedGeometry_ ? skinnedGeometry_->indexBuffer : typename Backend::BufferHandle{};
    }
    const std::vector<MeshBatch> &SkinnedBatches() const
    {
        return skinnedBatches_;
    }
    const float *PaletteData() const
    {
        return paletteData_.empty() ? nullptr : paletteData_.data();
    }
    int BoneCount() const
    {
        return static_cast<int>(nodes_.size());
    }
    const ActorSkinningParameters &SkinningParameters() const { return skinningParameters_; }

    void Shutdown()
    {
        if (textureOwner_)
        {
            textureOwner_->ReleaseOwner(&ownerTokens_[0]);
            textureOwner_->ReleaseOwner(&ownerTokens_[1]);
            textureOwner_ = nullptr;
        }
        replaceTextures_ = false;

        mesh_.Shutdown();
        textures_.Clear();
        skinnedGeometry_.reset();
        skinnedBatches_.clear();
        skinnedBounds_.Clear();
        nodes_.clear();
        paletteData_.clear();
        skinned_ = false;
        skinEligible_ = false;
        topologyRevision_ = poseRevision_ = 0;
        skinningParameters_ = {};
        source_ = {};
    }

    // Full topology/material submission; immutable frame snapshots keep prior buffers alive.
    bool UpdateDynamic(Device *device, Context *context, const ActorFrameMesh &mesh, DWORD renderTime,
                       TextureCache *textureCache)
    {
        source_ = {};
        if (!device || !context || !mesh_.UpdateDynamic(device, context, mesh))
            return false;
        skinned_ = false;
        topologyRevision_ = 0;
        poseRevision_ = ++nextPoseRevision_;
        replaceTextures_ = true;
        return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, true);
    }

    bool UpdateDeformed(Device *device, Context *context, const ActorFrameMesh &mesh, DWORD renderTime,
                        TextureCache *textureCache, bool deformationChanged = true)
    {
        if (!device || !context) return false;
        source_ = {};
        if (mesh.AssetTopologyRevision() != topologyRevision_) topologyRevision_ = 0;
        skinned_ = false;
        if (!deformationChanged && !mesh_.Empty())
            return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, false);
        const bool initializeTextures = mesh_.Empty();
        if (!mesh_.UpdateDeformed(device, context, mesh))
        {
            return false;
        }
        poseRevision_ = ++nextPoseRevision_;
        return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, initializeTextures);
    }

    // A pose, light and scale the resource already shows build nothing again; with an instance, its last skinning
    // state comes back while the other instances of the model take turns in the resource.
    bool UpdateAsset(Device *device, Context *context, ActorFrameMesh &source, const smLib3d::Pose &pose,
                     const POINT3D &lightDirection, double presentationScale, DWORD renderTime,
                     TextureCache *textureCache, ActorInstancePalette *instance = nullptr)
    {
        if (!device || !context || source.Empty()) return false;
        if (!source.AssetSource() || source.AssetSource().get() != &pose.Source())
            throw smLib3d::Error("Renderer pose belongs to a different model");
        if (!std::isfinite(presentationScale) || presentationScale <= 0)
            throw smLib3d::Error("Model presentation scale must be positive and finite");
        const bool topologyChanged = !topologyRevision_ || topologyRevision_ != source.AssetTopologyRevision();
        if (topologyChanged)
        {
            std::vector<SkinnedVertex> vertices;
            std::vector<SkinningNode> nodes;
            const bool eligible = source.BuildSkinningSource(vertices, nodes);
            std::shared_ptr<Geometry> geometry;
            if (eligible)
            {
                geometry = Backend::UploadSkinned(device, vertices, source.Indices());
                if (!geometry) return false;
            }
            // Captured frames retain their own geometry and texture leases.
            mesh_.Shutdown();
            replaceTextures_ = true;
            textures_.Clear();
            skinnedGeometry_ = std::move(geometry);
            nodes_ = std::move(nodes);
            skinnedBounds_.Clear();
            skinnedBatches_ = eligible ? source.Batches() : std::vector<MeshBatch>{};
            if (eligible) skinnedBounds_.Build(vertices, source.Indices(), skinnedBatches_);
            skinEligible_ = eligible;
            topologyRevision_ = source.AssetTopologyRevision();
        }
        skinned_ = skinEligible_;
        const SourceKey key{pose.Revision(), lightDirection, presentationScale};
        const bool deformationChanged = topologyChanged || !(source_ == key);
        if (!skinned_)
        {
            if (deformationChanged || mesh_.Empty())
                source.UpdateAssetPose(pose, &lightDirection, presentationScale);
            if (!UpdateDeformed(device, context, source, renderTime, textureCache, deformationChanged))
                return false;
            source_ = key;
            return true;
        }
        if (deformationChanged)
        {
            if (instance && instance->pose == key.pose && instance->topology == topologyRevision_ &&
                SameLight(instance->light, lightDirection) && instance->scale == presentationScale &&
                instance->bounds.size() == skinnedBatches_.size())
            {
                paletteData_ = instance->palette;
                skinningParameters_ = instance->parameters;
                for (std::size_t index = 0; index < skinnedBatches_.size(); ++index)
                {
                    auto &batch = skinnedBatches_[index];
                    const auto &bounds = instance->bounds[index];
                    batch.hasBounds = bounds.valid;
                    std::copy(bounds.minimum, bounds.minimum + 3, batch.boundsMin);
                    std::copy(bounds.maximum, bounds.maximum + 3, batch.boundsMax);
                }
                poseRevision_ = instance->revision;
            }
            else
            {
                BuildSkinningPalette(pose, nodes_, paletteData_, lightDirection, presentationScale,
                    skinningParameters_);
                skinnedBounds_.Update(paletteData_, skinnedBatches_, skinningParameters_.origin);
                poseRevision_ = ++nextPoseRevision_;
                if (instance)
                {
                    instance->pose = key.pose;
                    instance->topology = topologyRevision_;
                    instance->light = lightDirection;
                    instance->scale = presentationScale;
                    instance->palette = paletteData_;
                    instance->parameters = skinningParameters_;
                    instance->revision = poseRevision_;
                    instance->bounds.resize(skinnedBatches_.size());
                    for (std::size_t index = 0; index < skinnedBatches_.size(); ++index)
                    {
                        const auto &batch = skinnedBatches_[index];
                        auto &bounds = instance->bounds[index];
                        bounds.valid = batch.hasBounds;
                        std::copy(batch.boundsMin, batch.boundsMin + 3, bounds.minimum);
                        std::copy(batch.boundsMax, batch.boundsMax + 3, bounds.maximum);
                    }
                }
            }
            source_ = key;
        }
        return UpdateTextures(device, context, skinnedBatches_, renderTime, textureCache, topologyChanged);
    }

    bool UpdateTextures(Device *device, Context *context, TextureCache *cache, DWORD renderTime)
    {
        if (!device || !context || !HasMesh()) return false;
        return UpdateTextures(device, context, skinned_ ? skinnedBatches_ : mesh_.Batches(), renderTime, cache, false);
    }

  protected:
    const Geometry *GeometryData() const
    {
        return skinnedGeometry_.get();
    }

  private:
    static bool SameLight(const POINT3D &a, const POINT3D &b)
    {
        return a.x == b.x && a.y == b.y && a.z == b.z;
    }
    // The pose, light and scale the resource's deformation or palette was last built from.
    struct SourceKey
    {
        std::uint64_t pose = 0;
        POINT3D light{};
        double scale = 0;
        bool operator==(const SourceKey &other) const
        {
            return pose == other.pose && SameLight(light, other.light) && scale == other.scale;
        }
    };
    SourceKey source_;

    // A replaced texture set is requested under the other owner token before the
    // previous set is released, so textures shared by both stay resident (asset
    // textures prepared off-thread would otherwise be dropped and prepared again).
    bool UpdateTextures(Device *device, Context *context, const std::vector<MeshBatch> &batches, DWORD renderTime,
                        TextureCache *cache, bool initializeAll)
    {
        TextureCache *previousCache = textureOwner_;
        const void *previousOwner = &ownerTokens_[ownerToken_];
        const bool replace = replaceTextures_;
        if (replace) ownerToken_ ^= 1u;
        replaceTextures_ = false;
        const void *owner = &ownerTokens_[ownerToken_];
        textureOwner_ = cache;
        textures_.Update(batches, renderTime, initializeAll, cache != nullptr, [&](const Priston::Render::TextureReference *texture) {
            return Backend::LoadTexture(device, context, cache, texture, owner);
        }, [&](const MeshBatch &batch, unsigned stage, const smLib3d::Texture &texture, auto *pending) {
            return cache->LoadAsset(device, context, texture, *batch.assetDirectory,
                ResolveAssetTextureUsage(batch, stage), owner, pending);
        });
        if (replace && previousCache) previousCache->ReleaseOwner(previousOwner);
        return true;
    }

    std::shared_ptr<Geometry> skinnedGeometry_;
    inline static std::uint64_t nextPoseRevision_ = 0;
    std::uint64_t poseRevision_ = 0, topologyRevision_ = 0;
    TextureCache *textureOwner_ = nullptr;
    char ownerTokens_[2] = {};
    unsigned ownerToken_ = 0;
    bool replaceTextures_ = false;
    MeshType mesh_;
    BatchTextureResources<typename Backend::TextureHandle> textures_;
    bool skinned_ = false, skinEligible_ = false;
    std::vector<MeshBatch> skinnedBatches_;
    SkinnedBounds skinnedBounds_;
    std::vector<SkinningNode> nodes_;
    std::vector<float> paletteData_;
    ActorSkinningParameters skinningParameters_;
};
} // namespace Priston::Render
