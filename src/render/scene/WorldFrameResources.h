#pragma once

#include <deque>
#include <unordered_map>
#include <memory>
#include <vector>
#include <optional>

#include "render/backends/BackendTypes.h"
#include "render/scene/MeshLod.h"
#include "render/scene/WorldBatchState.h"

namespace Priston::Render
{
// Ordered color submissions. All source data is copied or pinned at capture;
// replay and release take place on the render thread with a live device.
class WorldFrameResources
{
public:
    struct Snapshot
    {
        ModernMesh mesh;
        std::shared_ptr<const ModernSkinnedGeometry> skinnedGeometry;
        std::vector<WorldBatchState> batches;
        std::vector<ModernBatchTextureSet> textures;
        std::vector<std::shared_ptr<const ModernTextureResource>> texturePins;
        StageShaderConstants constants{};
        // The lights the draw takes: one copy a frame of a list with a revision, shared by its snapshots.
        std::shared_ptr<const FramePointLights> lights;
        const FramePointLights& Lights() const
        {
            static const FramePointLights none{};
            return lights ? *lights : none;
        }
        float worldAnchor[3]{};
        // kSkinningPaletteFloats a bone.
        std::vector<float> palette;
        std::uint64_t poseRevision = 0;
        bool depthWrite = true;
        bool receiveDirectionalShadow = false;
        bool receivePointShadow = false;
        void Clear();
    };

    void Capture(const ModernStageResources& resource, ModernTextureCache& cache,
        const StageShaderConstants& constants, const FramePointLights& lights,
        DWORD time, bool depthWrite, bool receiveDirectionalShadow = false, bool receivePointShadow = false,
        const LodView* lod = nullptr);
    void Capture(const ModernActorResources& resource, ModernTextureCache& cache,
        const StageShaderConstants& constants, const FramePointLights& lights,
        const float worldAnchor[3], DWORD time, bool depthWrite, bool receiveDirectionalShadow = false,
        bool receivePointShadow = false, ModernTextureHandle overlay = {}, const float* overlayOffset = nullptr,
        std::optional<BlendMode> blend = {}, const LodView* lod = nullptr);
    const Snapshot& Get(std::size_t index) const;
    std::size_t Size() const { return used_; }
    void Clear();

private:
    Snapshot& Next(const StageShaderConstants& constants, const FramePointLights& lights,
        bool depthWrite);
    void CaptureBatches(Snapshot& snapshot, const std::vector<MeshBatch>& batches,
        const std::vector<ModernBatchTextureSet>& textures, ModernTextureCache& cache, DWORD time,
        ModernTextureHandle overlay = {}, const float* overlayOffset = nullptr);
    std::shared_ptr<const FramePointLights> FrameLights(const FramePointLights& lights);
    std::deque<Snapshot> snapshots_;
    std::size_t used_ = 0;
    std::unordered_map<std::uint64_t, std::shared_ptr<const FramePointLights>> frameLights_;
};
}
