#include "render/scene/RenderSystem.h"
#include "render/passes/LightingQuality.h"
#include "render/scene/ClipVolume.h"
#include "render/passes/ShadowMaterialPolicy.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace Priston::Render
{
void ModernRenderSystem::SetPointShadowFocus(const POINT3D* focus)
{
    static const bool enabled = [] {
        const char* setting = std::getenv("PRISTON_POINT_SHADOWS");
        return (!setting || std::strcmp(setting, "off") != 0) &&
            ParsePointLightingQuality(std::getenv("PRISTON_POINT_LIGHTING")) > 0.5f;
    }();
    pointShadowFrameActive_ = focus && enabled && !renderingFailed_ &&
        (!pointShadowAllocationAttempted_ || pointShadowMap_.Ready());
    if(!focus) return; // End collection, retaining pending work for early-replay fallback.
    if(!pointShadowFrameActive_)
    {
        pendingPointShadows_ = false;
        pointShadowCache_ = {};
        pointShadowUpdateTime_ = {};
        return;
    }
    pointShadowFocus_[0] = static_cast<float>(focus->x) / fONE;
    pointShadowFocus_[1] = static_cast<float>(focus->y) / fONE;
    pointShadowFocus_[2] = static_cast<float>(focus->z) / fONE;
    pendingPointShadows_ = true;
}

void ModernRenderSystem::CollectPointShadowLights(const FramePointLights& lights, const StageShaderConstants& view)
{
    if(!pointShadowFrameActive_) return;
    const ClipVolume visible(view.worldViewProjection, true);
    for(unsigned int i = 0; i < std::min(lights.count, kMaxFramePointLights); ++i)
    {
        const auto& light = lights.lights[i];
        if(PointShadowScore(light, pointShadowFocus_) <= 0.0f) continue;
        MeshBatch influence{};
        influence.hasBounds = true;
        for(unsigned axis = 0; axis < 3; ++axis)
        {
            influence.boundsMin[axis] = light.positionRange[axis] - light.positionRange[3];
            influence.boundsMax[axis] = light.positionRange[axis] + light.positionRange[3];
        }
        if(!visible.Intersects(influence)) continue;
        unsigned int index = 0;
        for(; index < pointShadowCandidates_.count; ++index)
            if(SamePointShadowLight(light.positionRange, pointShadowCandidates_.lights[index].positionRange))
                break;
        if(index >= kMaxFramePointLights) continue;
        pointShadowCandidates_.lights[index] = light;
        if(index == pointShadowCandidates_.count) ++pointShadowCandidates_.count;
    }
    // Focus alone does not imply an authored visible lamp. Effect-only scenes
    // and empty candidate sets must not allocate the sixteen-light atlas.
    if(pointShadowCandidates_.count && !pointShadowAllocationAttempted_)
    {
        pointShadowAllocationAttempted_ = true;
        if(pointShadowMap_.Initialize(backend_.Device(), kPointShadowResolution, true))
            stageRenderer_.SetPointShadowTexture(pointShadowMap_.DepthResources()[0]);
        else
            pointShadowFrameActive_ = pendingPointShadows_ = false;
    }
}

void ModernRenderSystem::PopulatePointShadowConstants(StageShaderConstants* constants, bool receive) const
{
    if(!constants) return;
    std::fill(constants->pointShadowParameters, constants->pointShadowParameters + 4, 0.0f);
    for(auto& position : constants->pointShadowPositionRange) std::fill_n(position, 4, 0.0f);
    std::fill(constants->pointLightShadowSlots, constants->pointLightShadowSlots + 8, -1.0f);
    std::fill_n(constants->pointShadowStrength, kPointShadowLightCount, 0.0f);
    if(!receive || !pointShadowFrameActive_) return;
    constants->pointShadowParameters[1] = pointShadowMap_.TexelSize();
    constants->pointShadowParameters[2] = kPointShadowNearPlane;
    for(unsigned i = 0; i < kPointShadowLightCount; ++i)
    {
        const auto& slot = pointShadowCache_.Slots()[i];
        if(!slot.occupied || !slot.valid || slot.strength <= 0) continue;
        constants->pointShadowParameters[0] = static_cast<float>(i + 1);
        std::copy_n(slot.light.positionRange, 4, constants->pointShadowPositionRange[i]);
        constants->pointShadowStrength[i] = slot.strength;
    }
}

void ModernRenderSystem::UpdatePointShadows()
{
    if(!pendingPointShadows_ || !pointShadowMap_.Ready()) return;
    const Profiling::CpuDurationScope cpuScope(frameMetrics_.Enabled() ? &pointShadowCpuMs_ : nullptr);
    const auto firstShadowDraw = stageRenderer_.Statistics().shadowDraws;
    pendingPointShadows_ = false;
    const auto now = std::chrono::steady_clock::now();
    const float seconds = pointShadowUpdateTime_.time_since_epoch().count()
        ? std::chrono::duration<float>(now - pointShadowUpdateTime_).count() : 1.0f / 60;
    pointShadowUpdateTime_ = now;
    pointShadowCache_.Select(pointShadowCandidates_, pointShadowFocus_, seconds);
    pointShadowCasterScratch_.reserve(actorShadowSubmissions_.size());
    for(unsigned slot = 0; slot < kPointShadowLightCount; ++slot)
    {
        const auto& resident = pointShadowCache_.Slots()[slot];
        if(!resident.occupied) continue;
        pointShadowCasterScratch_.clear();
        for(const auto& submission : actorShadowSubmissions_)
        {
            const auto& snapshot = shadowFrameResources_.Get(submission.snapshotIndex);
            if(std::any_of(snapshot.batches.begin(), snapshot.batches.end(), [&](const auto& batch) {
                // ReplayShadowBatches accepts native PBR/unlit casters without
                // a base image. Their pose changes must invalidate the same
                // resident maps as textured casters, including on removal.
                const bool nativeMaterial = batch.geometry.asset &&
                    batch.geometry.descriptor.shadingModel != ShadingModel::Priston;
                return batch.geometry.indexCount && (batch.hasBaseTexture || nativeMaterial) && BatchCastsShadow(batch.geometry) &&
                    PointShadowInfluenceIntersects(resident.light.positionRange, batch.geometry);
            })) pointShadowCasterScratch_.push_back(submission.poseRevision);
        }
        std::sort(pointShadowCasterScratch_.begin(), pointShadowCasterScratch_.end());
        pointShadowCasterScratch_.erase(std::unique(pointShadowCasterScratch_.begin(), pointShadowCasterScratch_.end()),
            pointShadowCasterScratch_.end());
        pointShadowCache_.SetCasterRevisions(slot, pointShadowCasterScratch_);
    }
    bool began = false;
    // Four background updates retain bounded static-scene work. A changed pose
    // cannot receive yesterday's own silhouette: refresh affected resident maps
    // this frame, including retiring maps, before replaying current geometry.
    for(unsigned update = 0; update < kPointShadowLightCount; ++update)
    {
        const int slot = pointShadowCache_.NextUpdate(update >= kPointShadowUpdatesPerFrame);
        if(slot < 0) break;
        if(!began) frameMetrics_.Begin(GpuProfilePass::PointShadows);
        pointShadowMap_.BeginCascade(backend_.Context(), static_cast<unsigned>(slot));
        began = true;
        for(unsigned int face = 0; face < kPointShadowFaceCount; ++face)
        {
            float matrix[16]{};
            if(!BuildPointShadowMatrix(matrix, pointShadowCache_.Slots()[slot].light.positionRange, face)) continue;
            pointShadowMap_.SetPointFace(backend_.Context(), slot, face);
            DrawShadowCasters(matrix);
        }
        pointShadowCache_.MarkRendered(static_cast<unsigned>(slot));
        ++pointShadowUpdates_;
    }
    if(began)
    {
        pointShadowMap_.EndCascades(backend_.Context());
        frameMetrics_.End(GpuProfilePass::PointShadows);
    }
    pointShadowDraws_ += stageRenderer_.Statistics().shadowDraws - firstShadowDraw;
}
}
