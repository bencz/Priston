#include "render/scene/RenderSystem.h"
#include "render/settings/GraphicsSettings.h"
#include "render/shared/TemporalAntialiasing.h"
#include "render/scene/ClipVolume.h"
#include "render/passes/ShadowMaterialPolicy.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>
#include "core/diagnostics/Log.h"

namespace Priston
{
namespace Render
{
	void ModernRenderSystem::PopulateDirectionalShadowConstants(StageShaderConstants *constants,
			bool receiveShadow) const
	{
		if(!constants)
			return;
		std::fill(&constants->lightViewProjection[0][0],
			&constants->lightViewProjection[0][0] +
			kDirectionalShadowCascadeCount * 16, 0.0f);
		std::fill(constants->shadowParameters, constants->shadowParameters + 4, 0.0f);
		std::fill(constants->shadowCascadeCoverage,
			constants->shadowCascadeCoverage + 4, 0.0f);
		std::fill(constants->shadowCascadeTexel, constants->shadowCascadeTexel + 4, 0.0f);
		constants->shadowReceiverOrigin[0] = static_cast<float>(activeShadowFrame_.focus.x) / fONE;
		constants->shadowReceiverOrigin[1] = static_cast<float>(activeShadowFrame_.focus.y) / fONE;
		constants->shadowReceiverOrigin[2] = static_cast<float>(activeShadowFrame_.focus.z) / fONE;
		if(!shadowFrameActive_ && pointShadowFrameActive_)
			std::copy_n(pointShadowFocus_, 3, constants->shadowReceiverOrigin);
		if(!receiveShadow || !DirectionalShadowsReady())
			return;
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			std::copy(shadowMatrices_[cascade], shadowMatrices_[cascade] + 16,
				constants->lightViewProjection[cascade]);
		constants->shadowParameters[0] = activeShadowFrame_.strength;
		constants->shadowParameters[1] = kShadowReceiverDepthBias;
		// Contact-hardening penumbrae (Ultra) and the wide tent (High and Ultra).
		const auto quality = Render::CurrentGraphicsSettings().shadowQuality;
		constants->shadowParameters[2] = quality == Render::ShadowQuality::Ultra ? kShadowSunTangent : 0.0f;
		constants->rayTracing[1] = quality == Render::ShadowQuality::Low ? 0.0f : 1.0f;
		constants->shadowParameters[3] =
			static_cast<float>(kDirectionalShadowCascadeCount);
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
		{
			constants->shadowCascadeCoverage[cascade] =
				kShadowReceiverRadius[cascade] / kShadowCaptureRadius[cascade];
			constants->shadowCascadeTexel[cascade] = shadowMap_.TexelSize(cascade);
		}
		constants->shadowCascadeCoverage[3] = kShadowCascadeBlendWidth;
		constants->shadowCascadeTexel[3] = static_cast<float>(temporalPhase_ % kTemporalJitterPhases);
		// The far cascade's whole capture: casters beyond it are not in the scene.
		constants->rayTracing[0] = 2.0f * kShadowCaptureRadius[kDirectionalShadowCascadeCount - 1];
	}

	void ModernRenderSystem::RecordRayScene(ModernContext &context)
	{
		const auto targets = context.SaveTargets();
		context.SetRenderTarget(rayScene_.CaptureTarget());
		const auto &statistics = stageRenderer_.Statistics(context);
		const std::uint64_t draws = statistics.shadowDraws, triangles = statistics.shadowTriangles;
		// Casters keep the level of detail their view drew, as the cascades do;
		// each range keeps its base image for reflections.
		ShadowCascadeReplay replay;
		replay.viewLod = true;
		replay.colorTextures = true;
		stageRenderer_.BeginRayCapture(context);
		DrawShadowCasters(context, shadowMatrices_[kDirectionalShadowCascadeCount - 1], &replay);
		stageRenderer_.EndShadowPass(&context);
		stageRenderer_.ExcludeShadowStatistics(context, draws, triangles);
		rayScene_.Build(context);
		context.RestoreTargets(targets);
	}

	bool ModernRenderSystem::ActorPassCastsShadow(const StageShaderConstants &constants) const
	{
		// smRender uses negative Color_A for vanish, after-images, projected
		// shadows and other translucent duplicates. Solid players/NPCs stay at
		// zero (or a positive flash adjustment) and must cast regardless of the
		// compatibility color pass's current depth-write flag.
		return (shadowFrameActive_ || pointShadowFrameActive_ || screenSpaceFrameActive_) &&
			constants.colorAdjustment[3] >= -0.5f;
	}

	void ModernRenderSystem::CaptureActorShadowSubmission(const ModernActorResources &resource,
			const float worldAnchor[3], DWORD renderTime, float alphaRef, std::optional<BlendMode> blend,
			const BatchLodState *lod, const void *instance)
	{
		ActorShadowSubmission submission;
		submission.snapshotIndex = shadowFrameResources_.Capture(resource, textureCache_, renderTime, blend, lod);
		submission.poseRevision = resource.PoseRevision();
		submission.alphaRef = alphaRef;
		std::copy(worldAnchor, worldAnchor + 3, submission.worldAnchor);
		if(resource.IsSkinned() && resource.PaletteData() && resource.BoneCount() > 0)
		{
			const auto& skin = resource.SkinningParameters();
			std::copy(std::begin(skin.origin), std::end(skin.origin), submission.assetOrigin);
			const std::size_t valueCount = static_cast<std::size_t>(
				std::min(resource.BoneCount(), static_cast<int>(kMaxSkinningBones))) * kSkinningPaletteFloats;
			submission.paletteOffset = shadowPaletteData_.size();
			submission.paletteCount = valueCount;
			shadowPaletteData_.insert(shadowPaletteData_.end(), resource.PaletteData(),
				resource.PaletteData() + valueCount);
			RecordInstancePose(resource, instance, submission);
		}
		actorShadowSubmissions_.push_back(std::move(submission));
		++actorShadowCasters_;
	}

	void ModernRenderSystem::SetDirectionalShadowFrame(const DirectionalShadowFrame *frame)
	{
		// The maps follow the shadow quality: a change sizes them again, and the cascades are rendered anew.
		const auto quality = Render::CurrentGraphicsSettings().shadowQuality;
		if(frame && frame->enabled && frame->strength > 0.001f && !renderingFailed_ &&
			(!directionalShadowAllocationAttempted_ || quality != directionalShadowQuality_))
		{
			directionalShadowAllocationAttempted_ = true;
			directionalShadowQuality_ = quality;
			if(!shadowMap_.Initialize(backend_.Device(), DirectionalShadowResolution(quality)) &&
				quality != Render::ShadowQuality::Low)
				shadowMap_.Initialize(backend_.Device(), DirectionalShadowResolution(Render::ShadowQuality::Low));
			stageRenderer_.SetShadowTextures(shadowMap_.Ready() ? shadowMap_.DepthResources() : nullptr);
			for(auto &state : shadowSnapStates_)
				state = {};
			for(bool &valid : shadowCascadeValid_)
				valid = false;
		}
		shadowFrameActive_ = frame && frame->enabled && frame->strength > 0.001f &&
			shadowMap_.Ready();
		if(!frame)
			return;
		if(!shadowFrameActive_)
		{
			pendingShadowFrameValid_ = false;
			for(auto &state : shadowSnapStates_)
				state = {};
			for(bool &valid : shadowCascadeValid_)
				valid = false;
			return;
		}
		activeShadowFrame_ = *frame;
		activeShadowFrame_.strength = std::clamp(activeShadowFrame_.strength, 0.0f, 1.0f);
		shadowFocusSeen_ = true;
		shadowFocusWorld_[0] = static_cast<float>(frame->focus.x) / fONE;
		shadowFocusWorld_[1] = static_cast<float>(frame->focus.y) / fONE;
		shadowFocusWorld_[2] = static_cast<float>(frame->focus.z) / fONE;
		pendingShadowFrame_ = activeShadowFrame_;
		pendingShadowFrameValid_ = true;
	}

	void ModernRenderSystem::CaptureActorShadow(const ModernActorResources &resource,
			const float worldAnchor[3], DWORD renderTime, float alphaRef)
	{
		if(shadowFrameActive_ || pointShadowFrameActive_ || screenSpaceFrameActive_)
			CaptureActorShadowSubmission(resource, worldAnchor, renderTime, alphaRef);
	}

	bool ModernRenderSystem::DirectionalShadowsReady() const
	{
		if(!shadowFrameActive_ || !shadowMap_.Ready())
			return false;
		for(bool valid : shadowCascadeValid_)
			if(!valid)
				return false;
		return true;
	}

	void ModernRenderSystem::DrawShadowCasters(ModernContext &context, const float* matrix,
		const ShadowCascadeReplay* cascadeReplay, bool motion)
	{
		DrawStageShadowCasters(context, matrix, ShadowBatchFilter::All, cascadeReplay, motion);
		DrawActorShadowCasters(context, matrix, nullptr, cascadeReplay, motion);
	}

	void ModernRenderSystem::DrawStageShadowCasters(ModernContext &context, const float* matrix,
		ShadowBatchFilter filter, const ShadowCascadeReplay* cascadeReplay, bool motion)
	{
		StageShaderConstants shadowConstants = {};
		std::copy(matrix, matrix + 16, shadowConstants.worldViewProjection);
		std::copy_n(surfaceClock_, 2, shadowConstants.surfaceMotion + 2);
		if(motion)
			std::copy_n(previousCameraValid_ ? previousCamera_ : matrix, 16, shadowConstants.previousViewProjection);
		for(const StageShadowSubmission &submission : stageShadowSubmissions_)
		{
			const auto &snapshot = shadowFrameResources_.Get(submission.snapshotIndex);
			shadowConstants.alphaRef = submission.alphaRef;
			stageRenderer_.DrawShadow(&context, snapshot.mesh,
				shadowConstants, snapshot.batches, &snapshot.textures, &snapshot.groups, filter, cascadeReplay);
		}
	}

	void ModernRenderSystem::DrawActorShadowCasters(ModernContext &context, const float* matrix,
		const std::vector<std::size_t>* candidates, const ShadowCascadeReplay* cascadeReplay, bool motion)
	{
		StageShaderConstants shadowConstants = {};
		const ClipVolume casterVolume(matrix, true);
		std::copy(matrix, matrix + 16, shadowConstants.worldViewProjection);
		std::copy_n(surfaceClock_, 2, shadowConstants.surfaceMotion + 2);
		if(motion)
			std::copy_n(previousCameraValid_ ? previousCamera_ : matrix, 16, shadowConstants.previousViewProjection);
		const auto drawActor = [&](const ActorShadowSubmission &submission)
		{
			const auto &snapshot = shadowFrameResources_.Get(submission.snapshotIndex);
			// A caster can project into the map even when its anchor lies outside
			// a world-XZ circle. Test the captured animated bounds in light space.
			if(!snapshot.batches.empty() && std::none_of(snapshot.batches.begin(), snapshot.batches.end(),
				[&](const auto &batch) {
					return batch.geometry.indexCount && casterVolume.Intersects(batch.geometry) &&
						!(cascadeReplay && cascadeReplay->Excludes(batch.geometry));
				}))
				return;
			shadowConstants.alphaRef = submission.alphaRef;
			if(snapshot.skinnedGeometry)
			{
				std::copy(std::begin(submission.assetOrigin), std::end(submission.assetOrigin), shadowConstants.actorOrigin);
				std::copy(std::begin(submission.hasPreviousPalette ? submission.previousOrigin : submission.assetOrigin),
					std::begin(submission.hasPreviousPalette ? submission.previousOrigin : submission.assetOrigin) + 4,
					shadowConstants.previousActorOrigin);
				if(submission.paletteCount == 0 ||
					submission.paletteOffset > shadowPaletteData_.size() ||
					submission.paletteCount > shadowPaletteData_.size() - submission.paletteOffset)
					return;
				const float *palette = shadowPaletteData_.data() + submission.paletteOffset;
				const float *previousPalette = motion && submission.hasPreviousPalette ?
					shadowPaletteData_.data() + submission.previousPaletteOffset : nullptr;
				stageRenderer_.DrawSkinnedShadow(&context,
					*snapshot.skinnedGeometry,
					snapshot.batches, palette,
					static_cast<int>(submission.paletteCount / kSkinningPaletteFloats), shadowConstants,
					&snapshot.textures, submission.poseRevision, &snapshot.groups, cascadeReplay, previousPalette,
					motion && submission.hasPreviousPalette ? submission.previousPoseRevision : 0);
			}
			else
			{
				std::fill(std::begin(shadowConstants.actorOrigin), std::end(shadowConstants.actorOrigin), 0.0f);
				stageRenderer_.DrawShadow(&context, snapshot.mesh,
					shadowConstants, snapshot.batches, &snapshot.textures, &snapshot.groups,
					ShadowBatchFilter::All, cascadeReplay);
			}
		};
		if(candidates)
			for(const std::size_t index : *candidates)
				drawActor(actorShadowSubmissions_[index]);
		else
			for(const ActorShadowSubmission &submission : actorShadowSubmissions_)
				drawActor(submission);
	}

	void ModernRenderSystem::UpdateDirectionalShadows()
	{
		if(PlanDirectionalShadows())
		{
			auto &context = *backend_.Context();
			for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
				RecordShadowCascade(context, cascade);
			if(rayCapturePlanned_)
				RecordRayScene(context);
		}
		FinishDirectionalShadows();
	}

	bool ModernRenderSystem::PlanDirectionalShadows()
	{
		directionalShadowsPlanned_ = rayCapturePlanned_ = false;
		if(!pendingShadowFrameValid_ || !shadowMap_.Ready())
			return false;
		// A moving directional source changes both projection and depth. Reusing
		// individual cascades at 1/2/4-frame cadences left adjacent maps with
		// different sun directions and made the shadow advance in visible steps.
		// Update the complete set atomically, as the validated TestEngine path.
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
		{
			BuildDirectionalLightViewProjection(shadowMatrices_[cascade],
				pendingShadowFrame_.lightDirection, pendingShadowFrame_.focus,
				kShadowCaptureRadius[cascade], kShadowCascadeDepth[cascade],
				shadowMap_.Resolution(cascade), &shadowSnapStates_[cascade]);
			shadowCascadeValid_[cascade] = true;
		}
		directionalShadowsPlanned_ = true;
		if(rayScene_.Ready())
		{
			const float origin[3] = {static_cast<float>(pendingShadowFrame_.focus.x) / fONE,
				static_cast<float>(pendingShadowFrame_.focus.y) / fONE,
				static_cast<float>(pendingShadowFrame_.focus.z) / fONE};
			rayCapturePlanned_ = rayScene_.BeginCapture(origin);
		}
		pendingShadowFrameValid_ = false;
		return true;
	}

	// World units added to a cascade's twice-filter reach around the camera's view: the receivers' normal offset and
	// the softest penumbra's search.
	static constexpr float kSunReceiverMargin = 32.0f;

	void ModernRenderSystem::RecordShadowCascade(ModernContext &context, unsigned int cascade)
	{
		const auto measuredPass = static_cast<GpuProfilePass>(
			static_cast<unsigned int>(GpuProfilePass::Shadow0) + cascade);
		frameMetrics_.Begin(measuredPass, context);
		shadowMap_.BeginCascade(&context, cascade);
		stageRenderer_.BeginShadowPass(context);
		// Receivers that sample this cascade lie outside the inner cascade's
		// blend-free core; casters inside it, less the filter reach, skip it.
		ShadowCascadeReplay cascadeReplay;
		cascadeReplay.viewLod = true;
		const float reach = kShadowCascadeFilterReach * 2.0f * kShadowCaptureRadius[cascade] /
			static_cast<float>(shadowMap_.Resolution(cascade));
		// Casters no receiver in the camera's view takes. The maps are refit every frame for this camera; a local
		// probe capture or the ray scene reads them from elsewhere, so those frames draw every caster.
		SunReceiverView receivers;
		if(frameCameraValid_ && !localCaptureFrame_ && !rayCapturePlanned_)
		{
			receivers.Build(frameCamera_, pendingShadowFrame_.lightDirection, 2.0f * reach + kSunReceiverMargin);
			cascadeReplay.receivers = &receivers;
		}
		if(cascade > 0)
		{
			const unsigned int inner = cascade - 1;
			cascadeReplay.innerMatrix = shadowMatrices_[inner];
			cascadeReplay.limit = kShadowReceiverRadius[inner] / kShadowCaptureRadius[inner] -
				kShadowCascadeBlendWidth - reach / kShadowCaptureRadius[inner] - 0.0001f;
		}
		DrawShadowCasters(context, shadowMatrices_[cascade], &cascadeReplay);
		stageRenderer_.RecordShadowCascadeUpdate(context);
		stageRenderer_.EndShadowPass(&context);
		shadowMap_.EndCascades(&context);
		frameMetrics_.End(measuredPass, context);
	}

	void ModernRenderSystem::FinishDirectionalShadows()
	{
		if(directionalShadowsPlanned_ && Render::CurrentDeveloperSettings().shadowTrace)
		{
			using Clock = std::chrono::steady_clock;
			static Clock::time_point nextTrace{};
			static float previousMatrix[16]{};
			const auto now = Clock::now();
			if(now >= nextTrace)
			{
				nextTrace = now + std::chrono::seconds(5);
				float matrixDelta = 0.0f;
				for(unsigned int element = 0; element < 16; ++element)
					matrixDelta = std::max(matrixDelta,
						std::fabs(shadowMatrices_[0][element] - previousMatrix[element]));
				std::copy(shadowMatrices_[0], shadowMatrices_[0] + 16, previousMatrix);
				const auto &stats = stageRenderer_.Statistics();
				Log::getInstance()->output(LOG_DEBUG,
					"Shadow replay: frame=%llu sun=(%.6f,%.6f,%.6f) cascades=%llu draws=%llu stages=%zu actors=%zu matrixDelta=%.9g",
					static_cast<unsigned long long>(renderFrameIndex_),
					pendingShadowFrame_.lightDirection[0], pendingShadowFrame_.lightDirection[1],
					pendingShadowFrame_.lightDirection[2],
					static_cast<unsigned long long>(stats.shadowCascadesUpdated),
					static_cast<unsigned long long>(stats.shadowDraws),
					stageShadowSubmissions_.size(), actorShadowSubmissions_.size(), matrixDelta);
			}
		}
		directionalShadowsPlanned_ = rayCapturePlanned_ = false;
		stageShadowSubmissions_.clear();
		actorShadowSubmissions_.clear();
		shadowPaletteData_.clear();
		shadowFrameResources_.Clear();
	}

}
}
