#pragma once

#include "render/scene/SkinnedBounds.h"
#include "render/shared/BatchTextures.h"
#include <cstdint>
#include <memory>
#include <vector>

namespace Priston::Render
{
// Animation, topology selection, CPU fallback and pose caching have one owner.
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
    const ActorBoneLighting *BoneLightingData() const
    {
        return boneLighting_.empty() ? nullptr : boneLighting_.data();
    }
    int BoneCount() const
    {
        return static_cast<int>(bones_.size());
    }
    void SetRenderScale(float scale)
    {
        renderScale_ = scale;
    }

    void Shutdown()
    {
        if (textureOwner_)
        {
            textureOwner_->ReleaseOwner(this);
            textureOwner_ = nullptr;
        }

        mesh_.Shutdown();
        frameMesh_.Clear();
        textures_.Clear();
        skinnedGeometry_.reset();
        skinnedBatches_.clear();
        skinnedBounds_.Clear();
        bones_.clear();
        paletteData_.clear();
        boneLighting_.clear();
        skinned_ = false;
        skinnedPattern_ = 0;
        cpuPattern_ = nullptr;
        topologySelection_ = {};
        topologySelectionValid_ = false;
        paletteOverflow_ = false;
        MarkDirty();
    }

    bool UpdateDeformed(Device *device, Context *context, const ActorFrameMesh &mesh, DWORD renderTime,
                        TextureCache *textureCache)
    {
        const bool initializeTextures = mesh_.Empty();
        skinned_ = false;
        if (!mesh_.UpdateDeformed(device, context, mesh))
        {
            return false;
        }
        poseRevision_ = ++nextPoseRevision_;
        return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, initializeTextures);
    }

    bool Update(Device *device, Context *context, smPAT3D &pattern, const PatternObjectSelection &selection,
                const POINT3D &position, const POINT3D &angle, const POINT3D &lightDirection,
                SMotionStEndInfo *frameInfo, smPAT3D *talkPattern, DWORD renderTime, TextureCache *textureCache)
    {
        if (!device || !context)
            return false;

        DWORD frameInfoStart = FrameInfoStart(frameInfo);
        DWORD frameInfoEnd = FrameInfoEnd(frameInfo);

        const bool topologyChanged =
            !topologySelectionValid_ || topologySelection_ != selection ||
            (cpuPattern_ != &pattern && (!skinned_ || skinnedPattern_ != &pattern || !SkinnedVertexBuffer()));
        if (topologyChanged)
        {
            if (!BuildSkinnedStatic(device, pattern, selection))
            {
                skinned_ = false;
                if (!paletteOverflow_)
                {
                    return false;
                }
                cpuPattern_ = &pattern;
            }
            else
            {
                skinned_ = true;
                skinnedPattern_ = &pattern;
                cpuPattern_ = nullptr;
            }
            topologySelection_ = selection;
            topologySelectionValid_ = true;
            MarkDirty();
        }
        if (cpuPattern_ == &pattern)
        {
            const bool initialize = lastPattern_ != &pattern || mesh_.Empty();
            const bool changed = initialize || pattern.Frame < 0 || lastFrame_ != pattern.Frame ||
                                 !SamePoint(lastPosition_, position) || !SamePoint(lastAngle_, angle) ||
                                 lastFrameInfoStart_ != frameInfoStart || lastFrameInfoEnd_ != frameInfoEnd ||
                                 !SamePoint(lastLightDirection_, lightDirection) || lastRenderScale_ != renderScale_ ||
                                 talkPattern != nullptr;
            if (changed)
            {
                if (!frameMesh_.BuildFromPattern(pattern, selection, position, angle, lightDirection, frameInfo,
                                                 talkPattern))
                {
                    return false;
                }
                WorldVertex *vertices = frameMesh_.DeformedVertices();
                for (std::size_t index = 0; index < frameMesh_.Vertices().size(); ++index)
                {
                    WorldVertex &vertex = vertices[index];
                    vertex.x = FixedToWorldF(position.x) + (vertex.x - FixedToWorldF(position.x)) * renderScale_;
                    vertex.y = FixedToWorldF(position.y) + (vertex.y - FixedToWorldF(position.y)) * renderScale_;
                    vertex.z = FixedToWorldF(position.z) + (vertex.z - FixedToWorldF(position.z)) * renderScale_;
                }
                if (!mesh_.UpdateDynamic(device, context, frameMesh_))
                {
                    return false;
                }
                poseRevision_ = ++nextPoseRevision_;
                lastPattern_ = &pattern;
                lastFrame_ = pattern.Frame;
                lastPosition_ = position;
                lastAngle_ = angle;
                lastLightDirection_ = lightDirection;
                lastFrameInfoStart_ = frameInfoStart;
                lastFrameInfoEnd_ = frameInfoEnd;
                lastRenderScale_ = renderScale_;
            }
            return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, initialize);
        }
        if (lastPattern_ != &pattern)
        {
            GatherPalette(pattern, position, angle, lightDirection, frameInfo, talkPattern);
            lastPattern_ = &pattern;
            lastFrame_ = pattern.Frame;
            lastPosition_ = position;
            lastAngle_ = angle;
            lastLightDirection_ = lightDirection;
            lastFrameInfoStart_ = frameInfoStart;
            lastFrameInfoEnd_ = frameInfoEnd;
            lastRenderScale_ = renderScale_;
            return UpdateTextures(device, context, skinnedBatches_, renderTime, textureCache, true);
        }

        // Frame -1 uses caller-supplied matrices, which can change at the same position.
        bool poseChanged = pattern.Frame < 0 || lastFrame_ != pattern.Frame || !SamePoint(lastPosition_, position) ||
                           !SamePoint(lastAngle_, angle) || !SamePoint(lastLightDirection_, lightDirection) ||
                           lastFrameInfoStart_ != frameInfoStart || lastFrameInfoEnd_ != frameInfoEnd ||
                           lastRenderScale_ != renderScale_ || talkPattern != nullptr;

        if (poseChanged)
        {
            GatherPalette(pattern, position, angle, lightDirection, frameInfo, talkPattern);
            lastFrame_ = pattern.Frame;
            lastPosition_ = position;
            lastAngle_ = angle;
            lastLightDirection_ = lightDirection;
            lastFrameInfoStart_ = frameInfoStart;
            lastFrameInfoEnd_ = frameInfoEnd;
            lastRenderScale_ = renderScale_;
        }

        return UpdateTextures(device, context, skinnedBatches_, renderTime, textureCache, false);
    }

    bool UpdateFixedPattern(Device *device, Context *context, smPAT3D &pattern, const POINT3D &lightDirection,
                            DWORD renderTime, TextureCache *textureCache)
    {
        if (!device || !context)
            return false;

        skinned_ = false;
        if (lastPattern_ == &pattern && lastFrame_ == pattern.Frame && SamePoint(lastLightDirection_, lightDirection) &&
            lastRenderScale_ == renderScale_ && !mesh_.Empty())
        {
            return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, false);
        }

        if (!frameMesh_.BuildFromFixedPattern(pattern, lightDirection))
            return false;
        WorldVertex *fixedVertices = frameMesh_.DeformedVertices();
        for (std::size_t index = 0; index < frameMesh_.Vertices().size(); ++index)
        {
            WorldVertex &vertex = fixedVertices[index];
            vertex.x *= renderScale_;
            vertex.y *= renderScale_;
            vertex.z *= renderScale_;
        }

        if (!mesh_.UpdateDynamic(device, context, frameMesh_))
            return false;

        poseRevision_ = ++nextPoseRevision_;
        lastPattern_ = &pattern;
        lastFrame_ = pattern.Frame;
        lastPosition_ = {0, 0, 0};
        lastAngle_ = {0, 0, 0};
        lastLightDirection_ = lightDirection;
        lastRenderScale_ = renderScale_;
        lastFrameInfoStart_ = 0;
        lastFrameInfoEnd_ = 0;
        return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, true);
    }

    bool UpdateStageObject(Device *device, Context *context, smSTAGE_OBJ3D &stageObject, const POINT3D &lightDirection,
                           DWORD renderTime, TextureCache *textureCache)
    {
        if (!device || !context || !stageObject.Pattern)
            return false;

        smPAT3D &pattern = *stageObject.Pattern;
        skinned_ = false;
        if (lastPattern_ == &pattern && lastFrame_ == pattern.Frame && SamePoint(lastPosition_, stageObject.Posi) &&
            SamePoint(lastAngle_, stageObject.Angle) && SamePoint(lastLightDirection_, lightDirection) &&
            lastRenderScale_ == renderScale_ && !mesh_.Empty())
        {
            return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, false);
        }

        if (!frameMesh_.BuildFromStageObject(stageObject, lightDirection))
            return false;
        const float anchorX = FixedToWorldF(stageObject.Posi.x);
        const float anchorY = FixedToWorldF(stageObject.Posi.y);
        const float anchorZ = FixedToWorldF(stageObject.Posi.z);
        WorldVertex *stageVertices = frameMesh_.DeformedVertices();
        for (std::size_t index = 0; index < frameMesh_.Vertices().size(); ++index)
        {
            WorldVertex &vertex = stageVertices[index];
            vertex.x = anchorX + (vertex.x - anchorX) * renderScale_;
            vertex.y = anchorY + (vertex.y - anchorY) * renderScale_;
            vertex.z = anchorZ + (vertex.z - anchorZ) * renderScale_;
        }

        if (!mesh_.UpdateDynamic(device, context, frameMesh_))
            return false;

        poseRevision_ = ++nextPoseRevision_;
        lastPattern_ = &pattern;
        lastFrame_ = pattern.Frame;
        lastPosition_ = stageObject.Posi;
        lastAngle_ = stageObject.Angle;
        lastLightDirection_ = lightDirection;
        lastRenderScale_ = renderScale_;
        lastFrameInfoStart_ = 0;
        lastFrameInfoEnd_ = 0;
        return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, true);
    }

  protected:
    const Geometry *GeometryData() const
    {
        return skinnedGeometry_.get();
    }

  private:
    void GatherPalette(smPAT3D &pattern, const POINT3D &position, const POINT3D &angle, const POINT3D &lightDirection,
                       SMotionStEndInfo *frameInfo, smPAT3D *talkPattern)
    {
        // Run the same animation evaluation the CPU path (ActorFrameMesh::
        // BuildFromPattern) performed, so every bone's mWorld is current.
        POINT3D modelPosition = position;
        POINT3D modelAngle = angle;
        pattern.SetPosi(&modelPosition, &modelAngle);
        if (pattern.TmParent)
            pattern.TmParent->TmLastFrame = -1;
        else
            pattern.TmLastFrame = -1;
        if (talkPattern)
            pattern.SetFrame(pattern.Frame, talkPattern, frameInfo);
        else if (frameInfo)
            pattern.SetFrame(pattern.Frame, frameInfo);
        else
            pattern.SetFrame(pattern.Frame);

        if (paletteData_.size() != bones_.size() * 16)
            paletteData_.assign(bones_.size() * 16, 0.0f);
        if (boneLighting_.size() != bones_.size())
            boneLighting_.assign(bones_.size(), ActorBoneLighting{});

        for (size_t b = 0; b < bones_.size(); ++b)
        {
            BuildBonePaletteMatrix(bones_[b]->mWorld, position, &paletteData_[b * 16], renderScale_);
            BuildActorBoneLighting(bones_[b]->mWorld, bones_[b]->mLocal, lightDirection, &boneLighting_[b]);
        }
        skinnedBounds_.Update(paletteData_, skinnedBatches_);
        poseRevision_ = ++nextPoseRevision_;
    }

    void MarkDirty()
    {
        lastPattern_ = 0;
        lastFrame_ = -1;
        lastPosition_ = {0, 0, 0};
        lastAngle_ = {0, 0, 0};
        lastLightDirection_ = {0, 0, 0};
        lastFrameInfoStart_ = 0;
        lastFrameInfoEnd_ = 0;
    }

    bool BuildSkinnedStatic(Device *device, smPAT3D &pattern, const PatternObjectSelection &selection)
    {
        paletteOverflow_ = false;
        skinnedGeometry_.reset();
        skinnedBatches_.clear();
        skinnedBounds_.Clear();
        bones_.clear();
        paletteData_.clear();
        boneLighting_.clear();
        std::vector<SkinnedVertex> vertices;
        std::vector<unsigned int> indices;
        if (!BuildSkinnedMeshSource(pattern, selection, &vertices, &indices, &skinnedBatches_, &bones_,
                                    &paletteOverflow_))
            return false;
        skinnedBounds_.Build(vertices, indices, skinnedBatches_);
        skinnedGeometry_ = Backend::UploadSkinned(device, vertices, indices);
        if (!skinnedGeometry_)
            return false;
        paletteData_.assign(bones_.size() * 16, 0.0f);
        boneLighting_.assign(bones_.size(), ActorBoneLighting{});
        return true;
    }

    bool UpdateTextures(Device *device, Context *context, const std::vector<MeshBatch> &batches, DWORD renderTime,
                        TextureCache *cache, bool initializeAll)
    {
        textureOwner_ = cache;
        textures_.Update(batches, renderTime, initializeAll, cache != nullptr, [&](const smTEXTUREHANDLE *texture) {
            return Backend::LoadTexture(device, context, cache, texture, this);
        });
        return true;
    }
    static bool SamePoint(const POINT3D &a, const POINT3D &b)
    {
        return a.x == b.x && a.y == b.y && a.z == b.z;
    }
    static DWORD FrameInfoStart(const SMotionStEndInfo *info)
    {
        return info ? info->StartFrame : 0;
    }
    static DWORD FrameInfoEnd(const SMotionStEndInfo *info)
    {
        return info ? info->EndFrame : 0;
    }
    static float FixedToWorldF(int value)
    {
        return static_cast<float>(value) / fONE;
    }

    std::shared_ptr<Geometry> skinnedGeometry_;
    inline static std::uint64_t nextPoseRevision_ = 0;
    std::uint64_t poseRevision_ = 0;
    TextureCache *textureOwner_ = nullptr;
    MeshType mesh_;
    ActorFrameMesh frameMesh_;
    BatchTextureResources<typename Backend::TextureHandle> textures_;
    smPAT3D *lastPattern_ = nullptr;
    int lastFrame_ = -1;
    POINT3D lastPosition_{};
    POINT3D lastAngle_{};
    POINT3D lastLightDirection_{};
    DWORD lastFrameInfoStart_ = 0;
    DWORD lastFrameInfoEnd_ = 0;
    bool skinned_ = false;
    std::vector<MeshBatch> skinnedBatches_;
    SkinnedBounds skinnedBounds_;
    std::vector<smOBJ3D *> bones_;
    std::vector<float> paletteData_;
    std::vector<ActorBoneLighting> boneLighting_;
    float renderScale_ = 1.0f;
    smPAT3D *skinnedPattern_ = nullptr;
    smPAT3D *cpuPattern_ = nullptr;
    PatternObjectSelection topologySelection_{};
    bool topologySelectionValid_ = false;
    bool paletteOverflow_ = false;
    float lastRenderScale_ = 1.0f;
};
} // namespace Priston::Render
