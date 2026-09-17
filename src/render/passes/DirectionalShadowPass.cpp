#include "render/scene/RenderSystem.h"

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
		if(!receiveShadow || !DirectionalShadowsReady())
			return;
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			std::copy(shadowMatrices_[cascade], shadowMatrices_[cascade] + 16,
				constants->lightViewProjection[cascade]);
		constants->shadowParameters[0] = activeShadowFrame_.strength;
		// Keep the small receiver bias validated by TestEngine. The caster pass
		// already applies slope bias; a second large constant bias visibly erodes
		// contact shadows and makes silhouettes look swollen at cascade distance.
		constants->shadowParameters[1] = 0.00022f;
		constants->shadowParameters[2] = shadowMap_.TexelSize();
		constants->shadowParameters[3] =
			static_cast<float>(kDirectionalShadowCascadeCount);
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			constants->shadowCascadeCoverage[cascade] =
				kShadowReceiverRadius[cascade] / kShadowCaptureRadius[cascade];
		constants->shadowCascadeCoverage[3] = 0.08f;
	}

	bool ModernRenderSystem::ActorPassCastsDirectionalShadow(const StageShaderConstants &constants) const
	{
		// smRender uses negative Color_A for vanish, after-images, projected
		// shadows and other translucent duplicates. Solid players/NPCs stay at
		// zero (or a positive flash adjustment) and must cast regardless of the
		// compatibility color pass's current depth-write flag.
		return shadowFrameActive_ && constants.colorAdjustment[3] >= -0.5f;
	}

	void ModernRenderSystem::CaptureActorShadowSubmission(const ModernActorResources &resource,
			const float worldAnchor[3], DWORD renderTime, float alphaRef)
	{
		ActorShadowSubmission submission;
		submission.snapshotIndex = shadowFrameResources_.Capture(resource, textureCache_, renderTime);
		submission.alphaRef = alphaRef;
		std::copy(worldAnchor, worldAnchor + 3, submission.worldAnchor);
		if(resource.IsSkinned() && resource.PaletteData() && resource.BoneCount() > 0)
		{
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
		shadowFrameActive_ = frame && frame->enabled && frame->strength > 0.001f &&
			shadowMap_.Ready();
		if(!frame)
			return;
		if(!shadowFrameActive_)
		{
			pendingShadowFrameValid_ = false;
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
		if(shadowFrameActive_)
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
		if(!shadowSnapOriginValid_)
		{
			shadowSnapOrigin_ = pendingShadowFrame_.focus;
			shadowSnapOriginValid_ = true;
		}
		else
		{
			// Keep the snapping basis local when crossing large maps. Rotating a
			// texel grid around distant world zero amplifies tiny solar changes.
			const std::int64_t dx = (static_cast<std::int64_t>(pendingShadowFrame_.focus.x) -
				shadowSnapOrigin_.x) / fONE;
			const std::int64_t dy = (static_cast<std::int64_t>(pendingShadowFrame_.focus.y) -
				shadowSnapOrigin_.y) / fONE;
			const std::int64_t dz = (static_cast<std::int64_t>(pendingShadowFrame_.focus.z) -
				shadowSnapOrigin_.z) / fONE;
			constexpr std::int64_t kShadowOriginRebaseDistance = 4096;
			if(dx * dx + dy * dy + dz * dz >
				kShadowOriginRebaseDistance * kShadowOriginRebaseDistance)
			{
				shadowSnapOrigin_ = pendingShadowFrame_.focus;
				for(bool &valid : shadowCascadeValid_)
					valid = false;
			}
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
				shadowMap_.Resolution(), &shadowSnapOrigin_);
			const auto measuredPass = static_cast<GpuProfilePass>(
				static_cast<unsigned int>(GpuProfilePass::Shadow0) + cascade);
			frameMetrics_.Begin(measuredPass);
#if defined(PRISTON_RENDER_OPENGL)
			shadowMap_.BeginCascade(cascade);
#else
			shadowMap_.BeginCascade(backend_.Context(), cascade);
#endif
			beganShadowPass = true;
			StageShaderConstants shadowConstants = {};
			std::copy(matrix, matrix + 16, shadowConstants.worldViewProjection);
			for(const StageShadowSubmission &submission : stageShadowSubmissions_)
			{
				const auto &snapshot = shadowFrameResources_.Get(submission.snapshotIndex);
				StageShaderConstants submissionConstants = shadowConstants;
				submissionConstants.alphaRef = submission.alphaRef;
#if defined(PRISTON_RENDER_OPENGL)
				stageRenderer_.DrawShadow(snapshot.mesh, submissionConstants,
					snapshot.batches, &snapshot.textures);
#else
				stageRenderer_.DrawShadow(backend_.Context(), snapshot.mesh,
					submissionConstants, snapshot.batches, &snapshot.textures);
#endif
			}
			for(const ActorShadowSubmission &submission : actorShadowSubmissions_)
			{
				if(!ActorInsideShadowCascade(submission, kShadowCaptureRadius[cascade]))
					continue;
				const auto &snapshot = shadowFrameResources_.Get(submission.snapshotIndex);
				StageShaderConstants submissionConstants = shadowConstants;
				submissionConstants.alphaRef = submission.alphaRef;
				if(snapshot.skinnedGeometry)
				{
					if(submission.paletteCount == 0 ||
						submission.paletteOffset > shadowPaletteData_.size() ||
						submission.paletteCount > shadowPaletteData_.size() - submission.paletteOffset)
						continue;
					const float *palette = shadowPaletteData_.data() + submission.paletteOffset;
#if defined(PRISTON_RENDER_OPENGL)
					stageRenderer_.DrawSkinnedShadow(snapshot.skinnedGeometry->vertexArray,
#else
					stageRenderer_.DrawSkinnedShadow(backend_.Context(),
						snapshot.skinnedGeometry->vertexBuffer,
						snapshot.skinnedGeometry->indexBuffer,
#endif
						snapshot.batches, palette,
						static_cast<int>(submission.paletteCount / 16), submissionConstants,
						&snapshot.textures);
				}
				else
				{
#if defined(PRISTON_RENDER_OPENGL)
					stageRenderer_.DrawShadow(snapshot.mesh, submissionConstants,
						snapshot.batches, &snapshot.textures);
#else
					stageRenderer_.DrawShadow(backend_.Context(), snapshot.mesh,
						submissionConstants, snapshot.batches, &snapshot.textures);
#endif
				}
			}
			std::copy(matrix, matrix + 16, shadowMatrices_[cascade]);
			shadowCascadeValid_[cascade] = true;
			stageRenderer_.RecordShadowCascadeUpdate();
			frameMetrics_.End(measuredPass);
		}
		if(beganShadowPass)
		{
#if defined(PRISTON_RENDER_OPENGL)
			shadowMap_.EndCascades();
#else
			shadowMap_.EndCascades(backend_.Context());
#endif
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

	bool ModernRenderSystem::ActorInsideShadowCascade(const ActorShadowSubmission &submission,
			float radius) const
	{
		const float focusX = static_cast<float>(pendingShadowFrame_.focus.x) /
			static_cast<float>(fONE);
		const float focusZ = static_cast<float>(pendingShadowFrame_.focus.z) /
			static_cast<float>(fONE);
		const float dx = submission.worldAnchor[0] - focusX;
		const float dz = submission.worldAnchor[2] - focusZ;
		// Keep off-center casters that can project into the receiver volume.
		const float casterMargin = 320.0f;
		const float extent = radius + casterMargin;
		return dx * dx + dz * dz <= extent * extent;
	}
}
}
