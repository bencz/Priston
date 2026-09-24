#include "render/scene/RenderSystem.h"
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
		constants->shadowParameters[2] = shadowMap_.TexelSize();
		constants->shadowParameters[3] =
			static_cast<float>(kDirectionalShadowCascadeCount);
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			constants->shadowCascadeCoverage[cascade] =
				kShadowReceiverRadius[cascade] / kShadowCaptureRadius[cascade];
		constants->shadowCascadeCoverage[3] = 0.08f;
	}

	bool ModernRenderSystem::ActorPassCastsShadow(const StageShaderConstants &constants) const
	{
		// smRender uses negative Color_A for vanish, after-images, projected
		// shadows and other translucent duplicates. Solid players/NPCs stay at
		// zero (or a positive flash adjustment) and must cast regardless of the
		// compatibility color pass's current depth-write flag.
		return (shadowFrameActive_ || pointShadowFrameActive_) && constants.colorAdjustment[3] >= -0.5f;
	}

	void ModernRenderSystem::CaptureActorShadowSubmission(const ModernActorResources &resource,
			const float worldAnchor[3], DWORD renderTime, float alphaRef, std::optional<BlendMode> blend)
	{
		ActorShadowSubmission submission;
		submission.snapshotIndex = shadowFrameResources_.Capture(resource, textureCache_, renderTime, blend);
		submission.poseRevision = resource.PoseRevision();
		submission.alphaRef = alphaRef;
		std::copy(worldAnchor, worldAnchor + 3, submission.worldAnchor);
		if(resource.IsSkinned() && resource.PaletteData() && resource.BoneCount() > 0)
		{
			const auto& skin = resource.SkinningParameters();
			std::copy(std::begin(skin.origin), std::end(skin.origin), submission.assetOrigin);
			const std::size_t valueCount = static_cast<std::size_t>(
				std::min(resource.BoneCount(), static_cast<int>(kMaxSkinningBones))) * 16;
			submission.paletteOffset = shadowPaletteData_.size();
			submission.paletteCount = valueCount;
			shadowPaletteData_.insert(shadowPaletteData_.end(), resource.PaletteData(),
				resource.PaletteData() + valueCount);
		}
		actorShadowSubmissions_.push_back(std::move(submission));
		++actorShadowCasters_;
	}

	void ModernRenderSystem::SetDirectionalShadowFrame(const DirectionalShadowFrame *frame)
	{
		if(frame && frame->enabled && frame->strength > 0.001f &&
			!directionalShadowAllocationAttempted_ && !renderingFailed_)
		{
			directionalShadowAllocationAttempted_ = true;
			if(!shadowMap_.Initialize(backend_.Device(), kDirectionalShadowResolution))
				shadowMap_.Initialize(backend_.Device(), kDirectionalShadowFallbackResolution);
			if(shadowMap_.Ready())
				stageRenderer_.SetShadowTextures(shadowMap_.DepthResources());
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
		pendingShadowFrame_ = activeShadowFrame_;
		pendingShadowFrameValid_ = true;
	}

	void ModernRenderSystem::CaptureActorShadow(const ModernActorResources &resource,
			const float worldAnchor[3], DWORD renderTime, float alphaRef)
	{
		if(shadowFrameActive_ || pointShadowFrameActive_)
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

	void ModernRenderSystem::DrawShadowCasters(const float* matrix)
	{
		StageShaderConstants shadowConstants = {};
		const ClipVolume casterVolume(matrix, true);
		std::copy(matrix, matrix + 16, shadowConstants.worldViewProjection);
		for(const StageShadowSubmission &submission : stageShadowSubmissions_)
		{
			const auto &snapshot = shadowFrameResources_.Get(submission.snapshotIndex);
			StageShaderConstants submissionConstants = shadowConstants;
			submissionConstants.alphaRef = submission.alphaRef;
			stageRenderer_.DrawShadow(backend_.Context(), snapshot.mesh,
				submissionConstants, snapshot.batches, &snapshot.textures, &snapshot.groups);
		}
		for(const ActorShadowSubmission &submission : actorShadowSubmissions_)
		{
			const auto &snapshot = shadowFrameResources_.Get(submission.snapshotIndex);
			// A caster can project into the map even when its anchor lies outside
			// a world-XZ circle. Test the captured animated bounds in light space.
			if(!snapshot.batches.empty() && std::none_of(snapshot.batches.begin(), snapshot.batches.end(),
				[&](const auto &batch) {
					return batch.geometry.indexCount && casterVolume.Intersects(batch.geometry);
				}))
				continue;
			StageShaderConstants submissionConstants = shadowConstants;
			submissionConstants.alphaRef = submission.alphaRef;
			if(snapshot.skinnedGeometry)
			{
				std::copy(std::begin(submission.assetOrigin), std::end(submission.assetOrigin), submissionConstants.actorOrigin);
				if(submission.paletteCount == 0 ||
					submission.paletteOffset > shadowPaletteData_.size() ||
					submission.paletteCount > shadowPaletteData_.size() - submission.paletteOffset)
					continue;
				const float *palette = shadowPaletteData_.data() + submission.paletteOffset;
				stageRenderer_.DrawSkinnedShadow(backend_.Context(),
					*snapshot.skinnedGeometry,
					snapshot.batches, palette,
					static_cast<int>(submission.paletteCount / 16), submissionConstants,
					&snapshot.textures, submission.poseRevision, &snapshot.groups);
			}
			else
			{
				stageRenderer_.DrawShadow(backend_.Context(), snapshot.mesh,
					submissionConstants, snapshot.batches, &snapshot.textures, &snapshot.groups);
			}
		}
	}

	void ModernRenderSystem::UpdateDirectionalShadows()
	{
		if(!pendingShadowFrameValid_ || !shadowMap_.Ready())
		{
			stageShadowSubmissions_.clear();
			actorShadowSubmissions_.clear();
			shadowPaletteData_.clear();
			shadowFrameResources_.Clear();
			return;
		}

		bool beganShadowPass = false;
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
		{
			// A moving directional source changes both projection and depth. Reusing
			// individual cascades at 1/2/4-frame cadences left adjacent maps with
			// different sun directions and made the shadow advance in visible steps.
			// Update the complete set atomically, as the validated TestEngine path.
			float matrix[16] = {};
			BuildDirectionalLightViewProjection(matrix,
				pendingShadowFrame_.lightDirection, pendingShadowFrame_.focus,
				kShadowCaptureRadius[cascade], kShadowCascadeDepth[cascade],
				shadowMap_.Resolution(), &shadowSnapStates_[cascade]);
			const auto measuredPass = static_cast<GpuProfilePass>(
				static_cast<unsigned int>(GpuProfilePass::Shadow0) + cascade);
			frameMetrics_.Begin(measuredPass);
			shadowMap_.BeginCascade(backend_.Context(), cascade);
			beganShadowPass = true;
			DrawShadowCasters(matrix);
			std::copy(matrix, matrix + 16, shadowMatrices_[cascade]);
			shadowCascadeValid_[cascade] = true;
			stageRenderer_.RecordShadowCascadeUpdate();
			frameMetrics_.End(measuredPass);
		}
		if(beganShadowPass)
		{
			shadowMap_.EndCascades(backend_.Context());
		}
		pendingShadowFrameValid_ = false;
		static const bool traceSolarShadows = std::getenv("PRISTON_SHADOW_TRACE") != nullptr;
		if(traceSolarShadows)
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
		stageShadowSubmissions_.clear();
		actorShadowSubmissions_.clear();
		shadowPaletteData_.clear();
		shadowFrameResources_.Clear();
	}

}
}
