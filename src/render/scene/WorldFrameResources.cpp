#include "render/scene/WorldFrameResources.h"
#include "render/shared/WorldMaterialStages.h"

#include <algorithm>
#include <cassert>
#include <utility>

namespace Priston::Render
{
void WorldFrameResources::Snapshot::Clear()
{
    mesh.Shutdown();
    skinnedGeometry.reset();
    batches.clear();
    textures.clear();
    texturePins.clear();
    palette.clear();
    normalMatrices.clear();
    poseRevision = 0;
}

void WorldFrameResources::Clear()
{
    for(std::size_t index = 0; index < used_; ++index)
        snapshots_[index].Clear();
    used_ = 0;
}

WorldFrameResources::Snapshot& WorldFrameResources::Next(
    const StageShaderConstants& constants, const FramePointLights& lights, bool depthWrite)
{
    if(used_ == snapshots_.size())
        snapshots_.emplace_back();
    auto& snapshot = snapshots_[used_++];
    snapshot.constants = constants;
    snapshot.lights.count = std::min(lights.count, kMaxFramePointLights);
    // Inactive capacity is not part of the snapshot contract. Avoid copying
    // The whole fixed-capacity array per submission when few lights are active.
    std::copy_n(lights.lights, snapshot.lights.count, snapshot.lights.lights);
    snapshot.depthWrite = depthWrite;
    return snapshot;
}

const WorldFrameResources::Snapshot& WorldFrameResources::Get(std::size_t index) const
{
    assert(index < used_);
    return snapshots_[index];
}

void WorldFrameResources::CaptureBatches(Snapshot& snapshot,
    const std::vector<MeshBatch>& batches, const std::vector<ModernBatchTextureSet>& textures,
    ModernTextureCache& cache, DWORD time, ModernTextureHandle overlay, const float* overlayOffset)
{
    snapshot.batches.reserve(batches.size());
    snapshot.textures.resize(batches.size());
    snapshot.texturePins.reserve(batches.size() * kMaxMaterialTextureStages);
    auto overlayLease = overlayOffset ? cache.Pin(overlay) : nullptr;
    if(overlayLease) snapshot.texturePins.push_back(overlayLease);
    for(std::size_t index = 0; index < batches.size(); ++index)
    {
        snapshot.batches.push_back(CaptureWorldBatchState(batches[index], time));
        auto& captured = snapshot.textures[index];
        captured = {};
        if(index >= textures.size())
            continue;
        auto& state = snapshot.batches.back();
        const auto* base = ResolveBatchTexture(batches[index], time, 0);
        if(overlayLease && base && batches[index].legacyMaterial &&
            batches[index].legacyMaterial->TextureType == SMTEX_TYPE_MULTIMIX)
            ConfigureEquipmentOverlay(state, overlayOffset, base->MapOpacity != 0);
        else if(overlayLease && batches[index].asset && batches[index].assetMaterial != smLib3d::NoIndex)
        {
            const auto &material = batches[index].asset->Data().materials[batches[index].assetMaterial];
            const auto *image = ResolveAssetBatchTexture(batches[index], time, 0);
            if(material.model == smLib3d::MaterialModel::Priston && material.textureMode == 0 && image)
                ConfigureEquipmentOverlay(state, overlayOffset, image->alphaCoverage);
        }
        for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
        {
            if(!state.texturePresent[stage])
                continue;
            if(state.equipmentOverlay && stage == 1)
            {
                captured.stages[stage] = overlay;
                continue;
            }
            auto lease = cache.Pin(textures[index].stages[stage]);
            if(lease)
            {
                captured.stages[stage] = textures[index].stages[stage];
                snapshot.texturePins.push_back(std::move(lease));
            }
        }
    }
}

void WorldFrameResources::Capture(const ModernStageResources& resource, ModernTextureCache& cache,
    const StageShaderConstants& constants, const FramePointLights& lights, DWORD time, bool depthWrite,
    bool receiveDirectionalShadow, bool receivePointShadow, const LodView* lod)
{
    auto& snapshot = Next(constants, lights, depthWrite);
    snapshot.receiveDirectionalShadow = receiveDirectionalShadow;
    snapshot.receivePointShadow = receivePointShadow;
    resource.Mesh().CaptureSnapshotInto(snapshot.mesh);
    CaptureBatches(snapshot, resource.Mesh().Batches(), resource.BatchTextures(), cache, time);
    if(lod && lod->state)
        lod->state->Apply(snapshot.batches, constants.worldViewProjection, lod->width, lod->height,
            lod->elapsedSeconds);
}

void WorldFrameResources::Capture(const ModernActorResources& resource, ModernTextureCache& cache,
    const StageShaderConstants& constants, const FramePointLights& lights,
    const float worldAnchor[3], DWORD time, bool depthWrite, bool receiveDirectionalShadow, bool receivePointShadow,
    ModernTextureHandle overlay, const float* overlayOffset, std::optional<BlendMode> blend, const LodView* lod)
{
    auto& snapshot = Next(constants, lights, depthWrite);
    snapshot.receiveDirectionalShadow = receiveDirectionalShadow;
    snapshot.receivePointShadow = receivePointShadow;
    std::copy(worldAnchor, worldAnchor + 3, snapshot.worldAnchor);
    if(resource.IsSkinned())
    {
        snapshot.poseRevision = resource.PoseRevision();
        const auto& skin = resource.SkinningParameters();
        std::copy(std::begin(skin.origin), std::end(skin.origin), snapshot.constants.actorOrigin);
        std::copy(std::begin(skin.light), std::end(skin.light), snapshot.constants.actorSkinLight);
        snapshot.skinnedGeometry = resource.CaptureSkinnedGeometry();
        const int boneCount = std::clamp(resource.BoneCount(), 0, static_cast<int>(kMaxSkinningBones));
        if(boneCount && resource.PaletteData() && resource.NormalMatricesData())
        {
            snapshot.palette.assign(resource.PaletteData(), resource.PaletteData() + boneCount * 16);
            snapshot.normalMatrices.assign(resource.NormalMatricesData(), resource.NormalMatricesData() + boneCount);
        }
    }
    else
        resource.Mesh().CaptureSnapshotInto(snapshot.mesh);
    CaptureBatches(snapshot, resource.IsSkinned() ? resource.SkinnedBatches() : resource.Mesh().Batches(),
        resource.BatchTextures(), cache, time, overlay, overlayOffset);
    if(blend)
        for(auto& batch : snapshot.batches) batch.geometry.descriptor.blendMode = *blend;
    if(lod && lod->state)
        lod->state->Apply(snapshot.batches, constants.worldViewProjection, lod->width, lod->height,
            lod->elapsedSeconds);
}
}
