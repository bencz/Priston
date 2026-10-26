#include "render/scene/RenderSystem.h"
#include "presentation/PresentationSettings.h"
#include "render/scene/ClipVolume.h"
#include "render/passes/ShadowMaterialPolicy.h"
#include "render/shared/LampFixtures.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <type_traits>

namespace Priston::Render
{
namespace
{
template<class Handle> std::uint64_t HandleKey(Handle handle)
{
    if constexpr(std::is_pointer_v<Handle>) return reinterpret_cast<std::uintptr_t>(handle);
    else return static_cast<std::uint64_t>(handle);
}

std::uint64_t FloatKey(float value)
{
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

// Everything that decides the depth a captured batch replays, besides its
// geometry. Opaque depth depends only on image presence; cutouts on the image.
std::uint64_t MixBatchKey(std::uint64_t key, std::size_t index, const ShadowBatchState& batch,
    const ModernBatchTextureSet* textures)
{
    const auto& descriptor = batch.geometry.descriptor;
    const bool nativeMask = batch.geometry.asset && descriptor.shadingModel != ShadingModel::Priston &&
        descriptor.alphaMode == static_cast<unsigned>(smLib3d::AlphaMode::Mask);
    const bool cutout = batch.alphaTest || nativeMask;
    key = MixShadowKey(key, index);
    key = MixShadowKey(key, std::uint64_t(batch.hasBaseTexture) | std::uint64_t(batch.alphaTest) << 1 |
        std::uint64_t(batch.alphaStage) << 2 | std::uint64_t(descriptor.blendMode) << 8);
    if(cutout)
        key = MixShadowKey(key, FloatKey(batch.uvOffset[0]) | FloatKey(batch.uvOffset[1]) << 32);
    if(textures)
        for(const unsigned stage : {0u, batch.alphaStage})
            key = MixShadowKey(key, cutout ? HandleKey(textures->stages[stage])
                : std::uint64_t(textures->stages[stage] != ModernTextureHandle{}));
    return key;
}

std::uint64_t CombineCasterKeys(std::uint64_t sum, std::size_t count)
{
    return count ? MixShadowKey(sum, count) : 0;
}

bool FiniteBounds(const MeshBatch& batch)
{
    if(!batch.hasBounds) return false;
    for(unsigned axis = 0; axis < 3; ++axis)
        if(!std::isfinite(batch.boundsMin[axis]) || !std::isfinite(batch.boundsMax[axis]) ||
            batch.boundsMin[axis] > batch.boundsMax[axis]) return false;
    return true;
}
}

void ModernRenderSystem::SetPointShadowFocus(const POINT3D* focus)
{
    const auto& settings = Presentation::CurrentGraphicsSettings();
    const bool enabled = settings.pointShadows && settings.pixelPointLighting;
    pointShadowFrameActive_ = focus && enabled && !renderingFailed_ &&
        (!pointShadowAllocationAttempted_ || pointShadowAtlas_.Ready());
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
    const float* matrix = view.worldViewProjection;
    if(!pointShadowViewsUnbounded_ && std::none_of(pointShadowViews_.begin(), pointShadowViews_.end(),
        [&](const auto& known) { return std::equal(known.begin(), known.end(), matrix); }))
    {
        if(pointShadowViews_.size() < kMaxPointShadowViews)
            std::copy_n(matrix, 16, pointShadowViews_.emplace_back().begin());
        else
            pointShadowViewsUnbounded_ = true;
    }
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
        if(pointShadowAtlas_.Initialize(backend_.Device(), kPointShadowResolution))
            stageRenderer_.SetPointShadowTextures(pointShadowAtlas_.View(), pointShadowAtlas_.StaticView());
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
    constants->pointShadowParameters[1] = pointShadowAtlas_.TexelSize();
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

std::uint64_t ModernRenderSystem::PointShadowStaticKey(const float light[4]) const
{
    std::uint64_t key = 0;
    for(const StageShadowSubmission& submission : stageShadowSubmissions_)
    {
        const auto& snapshot = shadowFrameResources_.Get(submission.snapshotIndex);
        key = MixShadowKey(MixShadowKey(key, submission.stageRevision), FloatKey(submission.alphaRef));
        const auto& batches = snapshot.batches;
        const bool grouped = snapshot.groups.size() ==
            (batches.size() + kShadowBatchGroupSize - 1) / kShadowBatchGroupSize;
        for(std::size_t i = 0; i < batches.size(); ++i)
        {
            if(grouped && i % kShadowBatchGroupSize == 0)
            {
                const auto& group = snapshot.groups[i / kShadowBatchGroupSize];
                if(group.hasBounds && !PointShadowInfluenceIntersects(light, group.minimum, group.maximum))
                {
                    i += std::min(kShadowBatchGroupSize, batches.size() - i) - 1;
                    continue;
                }
            }
            const auto& batch = batches[i];
            if(batch.timeVariant || !batch.geometry.indexCount ||
                !PointShadowInfluenceIntersects(light, batch.geometry)) continue;
            key = MixBatchKey(key, i, batch, i < snapshot.textures.size() ? &snapshot.textures[i] : nullptr);
        }
    }
    return key;
}

void ModernRenderSystem::PreparePointShadowCasters()
{
    const auto include = [](PointShadowCaster& caster, const MeshBatch& batch) {
        caster.casts = true;
        caster.bounded = caster.bounded && FiniteBounds(batch);
        for(unsigned axis = 0; caster.bounded && axis < 3; ++axis)
        {
            caster.minimum[axis] = std::min(caster.minimum[axis], batch.boundsMin[axis]);
            caster.maximum[axis] = std::max(caster.maximum[axis], batch.boundsMax[axis]);
        }
    };
    const auto reset = [](PointShadowCaster& caster) {
        caster = {};
        caster.bounded = true;
        std::fill_n(caster.minimum, 3, std::numeric_limits<float>::max());
        std::fill_n(caster.maximum, 3, std::numeric_limits<float>::lowest());
    };
    pointShadowActors_.resize(actorShadowSubmissions_.size());
    for(std::size_t index = 0; index < actorShadowSubmissions_.size(); ++index)
    {
        const auto& submission = actorShadowSubmissions_[index];
        const auto& snapshot = shadowFrameResources_.Get(submission.snapshotIndex);
        auto& caster = pointShadowActors_[index];
        reset(caster);
        std::uint64_t key = MixShadowKey(submission.poseRevision, FloatKey(submission.alphaRef));
        for(const float value : submission.worldAnchor) key = MixShadowKey(key, FloatKey(value));
        for(const float value : submission.assetOrigin) key = MixShadowKey(key, FloatKey(value));
        for(std::size_t i = 0; i < snapshot.batches.size(); ++i)
        {
            const auto& batch = snapshot.batches[i];
            // Shadow replay accepts native PBR/unlit casters without a base image.
            const bool nativeMaterial = batch.geometry.asset &&
                batch.geometry.descriptor.shadingModel != ShadingModel::Priston;
            if(!batch.geometry.indexCount || !(batch.hasBaseTexture || nativeMaterial) ||
                !BatchCastsShadow(batch.geometry)) continue;
            key = MixBatchKey(key, i, batch, i < snapshot.textures.size() ? &snapshot.textures[i] : nullptr);
            // Actors cast the level of detail their view drew (see the replay below).
            key = MixShadowKey(key, std::uint64_t(batch.viewFirstIndex) << 32 | batch.viewIndexCount);
            include(caster, batch.geometry);
        }
        caster.key = key;
    }
    // Animated stage cutouts and surface scripts (wind, water) are replayed with
    // the dynamic casters, never cached: their key follows the surface clock, so
    // the faces they reach recompose whenever it advances.
    pointShadowStageCasters_.clear();
    for(const StageShadowSubmission& submission : stageShadowSubmissions_)
    {
        const auto& snapshot = shadowFrameResources_.Get(submission.snapshotIndex);
        for(std::size_t i = 0; i < snapshot.batches.size(); ++i)
        {
            const auto& batch = snapshot.batches[i];
            if(!batch.timeVariant || !batch.geometry.indexCount || !BatchCastsShadow(batch.geometry)) continue;
            auto& caster = pointShadowStageCasters_.emplace_back();
            reset(caster);
            caster.key = MixShadowKey(MixBatchKey(MixShadowKey(MixShadowKey(0, submission.stageRevision),
                FloatKey(submission.alphaRef)), i, batch,
                i < snapshot.textures.size() ? &snapshot.textures[i] : nullptr), FloatKey(surfaceClock_[0]));
            include(caster, batch.geometry);
        }
    }
}

void ModernRenderSystem::UpdatePointShadows()
{
    if(PlanPointShadows())
        RecordPointShadows(*backend_.Context());
}

bool ModernRenderSystem::PlanPointShadows()
{
    if(!pendingPointShadows_ || !pointShadowAtlas_.Ready()) return false;
    const Profiling::CpuDurationScope cpuScope(frameMetrics_.Enabled() ? &pointShadowCpuMs_ : nullptr);
    pendingPointShadows_ = false;
    const auto now = std::chrono::steady_clock::now();
    const float seconds = pointShadowUpdateTime_.time_since_epoch().count()
        ? std::chrono::duration<float>(now - pointShadowUpdateTime_).count() : 1.0f / 60;
    pointShadowUpdateTime_ = now;
    pointShadowCache_.Select(pointShadowCandidates_, pointShadowFocus_, seconds);
    PreparePointShadowCasters();

    auto& plan = pointShadowPlan_;
    plan.staticSlots.clear();
    plan.dynamicDraws = false;
    // Two texels cover rasterization of casters whose centers lie inside the
    // projected bounds, plus float rounding of the rectangle itself.
    const float margin = 4.0f * pointShadowAtlas_.TexelSize();
    unsigned sampledFaces[kPointShadowLightCount]{};
    std::vector<ClipVolume> views;
    views.reserve(pointShadowViews_.size());
    for(const auto& view : pointShadowViews_) views.emplace_back(view.data(), true);
    const auto sampled = [&](const float* light, unsigned face) {
        if(pointShadowViewsUnbounded_) return true;
        float minimum[3], maximum[3];
        PointShadowFaceBounds(light, face, minimum, maximum);
        return std::any_of(views.begin(), views.end(),
            [&](const ClipVolume& view) { return view.Intersects(minimum, maximum); });
    };
    for(unsigned slot = 0; slot < kPointShadowLightCount; ++slot)
    {
        const auto& resident = pointShadowCache_.Slots()[slot];
        for(auto& casters : pointShadowFaceCasters_[slot]) casters.clear();
        for(unsigned face = 0; face < kPointShadowFaceCount; ++face)
            plan.projected[slot][face] = plan.stageDynamic[slot][face] = false;
        if(!resident.occupied) continue;
        const float* light = resident.light.positionRange;
        PointShadowCache::FaceKeys faceKeys{};
        for(unsigned face = 0; face < kPointShadowFaceCount; ++face)
        {
            if(sampled(light, face)) sampledFaces[slot] |= 1u << face;
            auto& rect = pointShadowFaceRects_[slot][face];
            rect = {};
            plan.projected[slot][face] = BuildPointShadowMatrix(plan.matrices[slot][face], light, face);
            if(!plan.projected[slot][face]) continue;
            const float* matrix = plan.matrices[slot][face];
            const ClipVolume volume(matrix, true);
            const auto reaches = [&](const PointShadowCaster& caster) {
                if(!caster.casts) return false;
                if(!caster.bounded) return true;
                return PointShadowInfluenceIntersects(light, caster.minimum, caster.maximum) &&
                    volume.Intersects(caster.minimum, caster.maximum);
            };
            const auto footprint = [&](const PointShadowCaster& caster) {
                return caster.bounded ? ProjectPointShadowBounds(matrix, caster.minimum, caster.maximum, margin)
                    : PointShadowRect::Full();
            };
            // Order-independent: submission order may change while casters do not.
            std::uint64_t sum = 0;
            std::size_t count = 0;
            auto& casters = pointShadowFaceCasters_[slot][face];
            for(std::size_t index = 0; index < pointShadowActors_.size(); ++index)
            {
                const auto& caster = pointShadowActors_[index];
                if(!reaches(caster) || (caster.bounded && IsLampFixture(light, caster.minimum, caster.maximum)))
                    continue;
                casters.push_back(index);
                sum += MixShadowKey(0, caster.key);
                ++count;
                rect.Include(footprint(caster));
            }
            for(const auto& caster : pointShadowStageCasters_)
            {
                if(!reaches(caster)) continue;
                plan.stageDynamic[slot][face] = true;
                sum += MixShadowKey(0, caster.key);
                ++count;
                rect.Include(footprint(caster));
            }
            faceKeys[face] = CombineCasterKeys(sum, count);
        }
        pointShadowCache_.SetKeys(slot, PointShadowStaticKey(light), faceKeys);
    }

    // Stage depth changes only with stage geometry, materials or light
    // placement; its bounded refresh never delays dynamic casters below.
    for(unsigned update = 0; update < kPointShadowStaticUpdatesPerFrame; ++update)
    {
        const int slot = pointShadowCache_.NextStaticUpdate();
        if(slot < 0) break;
        plan.staticSlots.push_back(static_cast<unsigned>(slot));
        pointShadowCache_.MarkStaticRendered(static_cast<unsigned>(slot));
    }
    // A changed pose cannot receive yesterday's silhouette: every stale face that
    // a receiver of this frame can sample, including faces of retiring maps, is
    // rebuilt before color replay. Other stale faces keep their pending keys and
    // rebuild once sampled; never-composed faces always build, since a map fades
    // in only once complete. New composed faces copy the whole static face;
    // otherwise only the area of previous and current dynamic casters returns to
    // static depth.
    bool composing = false;
    for(unsigned slot = 0; slot < kPointShadowLightCount; ++slot)
    {
        plan.faces[slot] = pointShadowCache_.ComposeMask(slot) &
            (sampledFaces[slot] | pointShadowCache_.UncomposedFaces(slot));
        plan.uncomposed[slot] = pointShadowCache_.UncomposedFaces(slot);
        if(!plan.faces[slot]) continue;
        composing = true;
        for(unsigned face = 0; face < kPointShadowFaceCount; ++face)
        {
            if(!(plan.faces[slot] & (1u << face))) continue;
            auto& composed = pointShadowComposedRects_[slot][face];
            if(!(plan.uncomposed[slot] & (1u << face)))
            {
                plan.restore[slot][face] = composed;
                plan.restore[slot][face].Include(pointShadowFaceRects_[slot][face]);
            }
            composed = pointShadowFaceRects_[slot][face];
            plan.dynamicDraws |= !pointShadowFaceCasters_[slot][face].empty() || plan.stageDynamic[slot][face];
        }
        pointShadowCache_.MarkComposed(slot, plan.faces[slot]);
        ++pointShadowUpdates_;
    }
    return composing || !plan.staticSlots.empty();
}

void ModernRenderSystem::RecordPointShadows(ModernContext& context)
{
    const Profiling::CpuDurationScope cpuScope(frameMetrics_.Enabled() ? &pointShadowCpuMs_ : nullptr);
    const auto& plan = pointShadowPlan_;
    const auto firstShadowDraw = stageRenderer_.Statistics(context).shadowDraws;
    frameMetrics_.Begin(GpuProfilePass::PointShadows, context);
    pointShadowAtlas_.BeginPass(&context);
    if(!plan.staticSlots.empty())
    {
        stageRenderer_.BeginShadowPass(context);
        for(const unsigned slot : plan.staticSlots)
        {
            const float* light = pointShadowCache_.Slots()[slot].light.positionRange;
            const float fixtureLight[4] = {light[0], light[1], light[2], kLampFixtureReach};
            stageRenderer_.SetCasterLight(context, fixtureLight);
            for(unsigned face = 0; face < kPointShadowFaceCount; ++face)
            {
                pointShadowAtlas_.BeginStaticFace(&context, slot, face);
                if(plan.projected[slot][face])
                    DrawStageShadowCasters(context, plan.matrices[slot][face], ShadowBatchFilter::Static);
            }
            stageRenderer_.SetCasterLight(context, nullptr);
        }
        stageRenderer_.EndShadowPass(&context);
    }
    for(unsigned slot = 0; slot < kPointShadowLightCount; ++slot)
        for(unsigned face = 0; face < kPointShadowFaceCount; ++face)
        {
            if(!(plan.faces[slot] & (1u << face))) continue;
            if(plan.uncomposed[slot] & (1u << face))
                pointShadowAtlas_.CopyStaticFace(&context, slot, face);
            else
                pointShadowAtlas_.RestoreStaticRect(&context, slot, face, plan.restore[slot][face]);
        }
    if(plan.dynamicDraws)
    {
        // An actor shadowed by a finer level of itself than its view drew gets
        // the finer triangles' shadows on its coarser surface.
        ShadowCascadeReplay actorReplay;
        actorReplay.viewLod = true;
        stageRenderer_.BeginShadowPass(context);
        for(unsigned slot = 0; slot < kPointShadowLightCount; ++slot)
            for(unsigned face = 0; face < kPointShadowFaceCount; ++face)
            {
                const auto& casters = pointShadowFaceCasters_[slot][face];
                if(!(plan.faces[slot] & (1u << face)) || (casters.empty() && !plan.stageDynamic[slot][face])) continue;
                pointShadowAtlas_.BindComposedFace(&context, slot, face);
                if(plan.stageDynamic[slot][face])
                {
                    const float* light = pointShadowCache_.Slots()[slot].light.positionRange;
                    const float fixtureLight[4] = {light[0], light[1], light[2], kLampFixtureReach};
                    stageRenderer_.SetCasterLight(context, fixtureLight);
                    DrawStageShadowCasters(context, plan.matrices[slot][face], ShadowBatchFilter::TimeVariant);
                    stageRenderer_.SetCasterLight(context, nullptr);
                }
                if(!casters.empty())
                    DrawActorShadowCasters(context, plan.matrices[slot][face], &casters, &actorReplay);
            }
        stageRenderer_.EndShadowPass(&context);
    }
    pointShadowAtlas_.EndPass(&context);
    frameMetrics_.End(GpuProfilePass::PointShadows, context);
    pointShadowDraws_ += stageRenderer_.Statistics(context).shadowDraws - firstShadowDraw;
}
}
