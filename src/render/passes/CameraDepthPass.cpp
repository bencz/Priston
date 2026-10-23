#include "render/scene/RenderSystem.h"
#include "render/shared/AmbientOcclusion.h"
#include "render/shared/TemporalAntialiasing.h"
#include "presentation/PresentationSettings.h"

#include <algorithm>
#include <cstdlib>

namespace Priston::Render
{
	namespace
	{
		bool AmbientOcclusionEnabled()
		{
			return Presentation::CurrentGraphicsSettings().ambientOcclusion;
		}
		bool ContactShadowsEnabled()
		{
			return Presentation::CurrentGraphicsSettings().contactShadows;
		}
		bool ScreenReflectionsEnabled()
		{
			return Presentation::CurrentGraphicsSettings().screenReflections;
		}
	}

	void ModernRenderSystem::TagFrameView(StageShaderConstants &constants)
	{
		constants.ambientOcclusion[0] = 0.0f;
		if(!screenSpaceFrameActive_)
			return;
		if(!frameCameraValid_)
		{
			std::copy_n(constants.worldViewProjection, 16, frameCamera_);
			std::copy_n(constants.cameraPosition, 3, frameCameraPosition_);
			frameCameraValid_ = true;
			// Until this frame's pass runs, as for an early replay, the previous
			// occlusion serves an unchanged camera.
			currentAmbientOcclusion_ = resolvedAmbientOcclusion_ &&
				std::equal(frameCamera_, frameCamera_ + 16, resolvedOcclusionCamera_);
		}
		// Only draws through the frame's camera match the camera depth.
		if(std::equal(frameCameraPosition_, frameCameraPosition_ + 3, constants.cameraPosition) &&
			SameCameraView(frameCamera_, constants.worldViewProjection, frameCameraPosition_))
			constants.ambientOcclusion[0] = 1.0f;
	}

	void ModernRenderSystem::UpdateCameraDepth(bool beforeReplay)
	{
		if(PlanCameraDepth(beforeReplay))
			RecordCameraDepth(*backend_.Context());
	}

	bool ModernRenderSystem::PlanCameraDepth(bool beforeReplay)
	{
		if(cameraDepthDone_ || !screenSpaceFrameActive_ || !frameCameraValid_)
			return false;
		cameraDepthDone_ = true;
		ResolveTemporalFrame();
		const bool motion = motionFrameActive_;
		const bool contact = ContactShadowsEnabled() && shadowFrameActive_;
		AmbientOcclusionShaderConstants constants;
		const bool ambient = beforeReplay && ambientOcclusion_.Ready() &&
			BuildAmbientOcclusionConstants(frameCamera_, frameCameraPosition_, sceneWidth_, sceneHeight_,
				contact ? activeShadowFrame_.lightDirection : nullptr, &constants);
		// Reflections read the previous frame's resolved scene: it must exist at
		// this size and show the same continuous view.
		const float dx = frameCameraPosition_[0] - previousCameraPosition_[0];
		const float dy = frameCameraPosition_[1] - previousCameraPosition_[1];
		const float dz = frameCameraPosition_[2] - previousCameraPosition_[2];
		const bool reflections = beforeReplay && ScreenReflectionsEnabled() && temporal_.Ready() &&
			temporalHistoryValid_ && previousCameraValid_ && temporal_.Width() == outputWidth_ &&
			temporal_.Height() == outputHeight_ && dx * dx + dy * dy + dz * dz < kTemporalCameraCut * kTemporalCameraCut;
		const bool volumetric = beforeReplay && volumetric_.Ready() && worldViewRequested_;
		if(!motion && !ambient && !reflections && !volumetric && !DepthOfFieldFrame())
			return false;
		if(motion)
			constants.filterParameters[3] = static_cast<float>(temporalPhase_ % 8);
		if(!backend_.Device() || !cameraDepth_.Prepare(*backend_.Device(), sceneWidth_, sceneHeight_, motion))
			return false;
		cameraDepthMotion_ = motion;
		cameraMotionValid_ = motion;
		cameraDepthRendered_ = true;
		screenReflectionFrame_ = reflections;
		stageRenderer_.SetScreenReflectionTextures(reflections ? temporal_.HistoryView() : ModernTextureHandle{},
			reflections ? cameraDepth_.DepthView() : ModernTextureHandle{});
		pendingAmbientOcclusion_ = ambient;
		pendingContactShadows_ = contact;
		pendingOcclusionConstants_ = constants;
		return true;
	}

	void ModernRenderSystem::RecordCameraDepth(ModernContext &context)
	{
		frameMetrics_.Begin(GpuProfilePass::CameraDepth, context);
		const bool motion = cameraDepthMotion_;
		if(cameraDepth_.Begin(backend_.Device(), &context, sceneWidth_, sceneHeight_, motion))
		{
			const auto firstDraw = stageRenderer_.Statistics(context).shadowDraws;
			const auto firstTriangle = stageRenderer_.Statistics(context).shadowTriangles;
			stageRenderer_.BeginShadowPass(context, motion, true);
			ShadowCascadeReplay replay;
			replay.viewLod = true;
			replay.cameraView = true;
			DrawShadowCasters(context, frameCamera_, &replay, motion);
			stageRenderer_.EndShadowPass(&context);
			cameraDepth_.End(&context);
			stageRenderer_.AttributeDepthPrepass(context, firstDraw, firstTriangle);
		}
		frameMetrics_.End(GpuProfilePass::CameraDepth, context);
	}

	void ModernRenderSystem::ResolveAmbientOcclusion()
	{
		if(PlanAmbientOcclusion())
			RecordAmbientOcclusion(*backend_.Context());
	}

	bool ModernRenderSystem::PlanAmbientOcclusion()
	{
		if(!pendingAmbientOcclusion_)
			return false;
		pendingAmbientOcclusion_ = false;
		if(backend_.Device() && ambientOcclusion_.Prepare(*backend_.Device(), sceneWidth_, sceneHeight_))
			return true;
		resolvedAmbientOcclusion_ = currentAmbientOcclusion_ = false;
		return false;
	}

	void ModernRenderSystem::RecordAmbientOcclusion(ModernContext &context)
	{
		frameMetrics_.Begin(GpuProfilePass::AmbientOcclusion, context);
		// Traced occlusion around the ray scene's origin; its sun ray finds the
		// contacts that the screen-space march would.
		const bool traced = rayScene_.Built() && ambientOcclusion_.RayTracingReady();
		if(traced)
			for(unsigned int axis = 0; axis < 3; ++axis)
				pendingOcclusionConstants_.rayParameters[axis] = frameCameraPosition_[axis] - rayScene_.Origin()[axis];
		if(ambientOcclusion_.Resolve(backend_.Device(), &context, cameraDepth_.DepthView(),
			sceneWidth_, sceneHeight_, pendingOcclusionConstants_, traced ? &rayScene_ : nullptr))
		{
			stageRenderer_.SetSceneOcclusionTexture(ambientOcclusion_.View());
			std::copy_n(frameCamera_, 16, resolvedOcclusionCamera_);
			resolvedAmbientOcclusion_ = currentAmbientOcclusion_ = true;
			resolvedContactShadows_ = pendingContactShadows_ && !traced;
		}
		else
			resolvedAmbientOcclusion_ = currentAmbientOcclusion_ = false;
		frameMetrics_.End(GpuProfilePass::AmbientOcclusion, context);
	}

	void ModernRenderSystem::PopulateAmbientOcclusion(StageShaderConstants &constants) const
	{
		const bool receive = currentAmbientOcclusion_ && constants.ambientOcclusion[0] > 0.5f;
		std::fill(std::begin(constants.ambientOcclusion), std::end(constants.ambientOcclusion), 0.0f);
		if(!receive)
			return;
		constants.ambientOcclusion[0] = 1.0f;
		constants.ambientOcclusion[1] = AmbientOcclusionEnabled() ? 1.0f : 0.0f;
		constants.ambientOcclusion[2] = resolvedContactShadows_ ? 1.0f : 0.0f;
		constants.ambientOcclusion[3] = kAmbientOcclusionDistanceTolerance;
	}
}
