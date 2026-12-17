#include "render/scene/RenderSystem.h"
#include "render/shared/AmbientOcclusion.h"
#include "render/shared/Atmosphere.h"
#include "render/shared/DepthOfField.h"
#include "render/shared/TemporalAntialiasing.h"
#include "render/shared/VolumetricLighting.h"
#include "render/settings/GraphicsSettings.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace Priston::Render
{

	void ModernRenderSystem::SetViewFocus(const POINT3D *focus)
	{
		viewFocusValid_ = focus != nullptr;
		if(!focus)
			return;
		viewFocus_[0] = static_cast<float>(focus->x) / fONE;
		viewFocus_[1] = static_cast<float>(focus->y) / fONE;
		viewFocus_[2] = static_cast<float>(focus->z) / fONE;
	}

	bool ModernRenderSystem::DepthOfFieldFrame() const
	{
		return depthOfField_.Ready() && worldViewRequested_ && viewFocusValid_;
	}

	void ModernRenderSystem::CaptureWorldLayer()
	{
		if(worldLayerCaptured_ || !worldViewRequested_ || !sceneCaptureActive_)
			return;
		worldLayerCaptured_ = filterEffect_.CaptureWorldLayer(backend_.Context(), outputWidth_, outputHeight_);
	}

	void ModernRenderSystem::CollectVolumetricLamps(const FramePointLights &lights)
	{
		// Draws of one frame share the bridge's light set until its revision changes.
		if(!volumetric_.Ready() || (&lights == volumetricLampSource_ && lights.count == volumetricLampSourceCount_ &&
			lights.revision == volumetricLampSourceRevision_))
			return;
		volumetricLampSource_ = &lights;
		volumetricLampSourceCount_ = lights.count;
		volumetricLampSourceRevision_ = lights.revision;
		for(unsigned int i = 0; i < std::min(lights.count, kMaxFramePointLights); ++i)
		{
			const auto &light = lights.lights[i];
			if(!light.castsShadow)
				continue;
			const auto end = volumetricLamps_.lights + volumetricLamps_.count;
			if(volumetricLamps_.count < kMaxFramePointLights && std::none_of(volumetricLamps_.lights, end,
				[&](const RenderPointLight &known) {
					return std::equal(known.positionRange, known.positionRange + 4, light.positionRange);
				}))
				volumetricLamps_.lights[volumetricLamps_.count++] = light;
		}
	}

	void ModernRenderSystem::PrepareVolumetricLight()
	{
		// World views with this frame's camera depth: sunlight through this
		// frame's cascades outdoors, lamps wherever they shine.
		volumetricFrame_ = false;
		if(!volumetric_.Ready() || !worldViewRequested_ || !cameraDepthRendered_ || !frameCameraValid_)
			return;
		const bool sun = DirectionalShadowsReady() && environmentLighting_.enabled;
		const float coverage[3] = {kShadowReceiverRadius[0] / kShadowCaptureRadius[0],
			kShadowReceiverRadius[1] / kShadowCaptureRadius[1], kShadowReceiverRadius[2] / kShadowCaptureRadius[2]};
		const float ground = shadowFocusSeen_ ? shadowFocusWorld_[1] : frameCameraPosition_[1];
		// The accumulated in-scattering continues while the camera does.
		const float dx = frameCameraPosition_[0] - previousCameraPosition_[0];
		const float dy = frameCameraPosition_[1] - previousCameraPosition_[1];
		const float dz = frameCameraPosition_[2] - previousCameraPosition_[2];
		const bool continuous = previousCameraValid_ &&
			dx * dx + dy * dy + dz * dz < kTemporalCameraCut * kTemporalCameraCut;
		if(!BuildVolumetricConstants(frameCamera_, frameCameraPosition_, continuous ? previousCamera_ : nullptr,
			continuous ? previousCameraPosition_ : nullptr, sun ? shadowMatrices_ : nullptr, coverage,
			environmentLighting_.toSun, environmentLighting_.sunlight, ground, static_cast<unsigned int>(renderFrameIndex_),
			sceneWidth_, sceneHeight_,
			Render::CurrentGraphicsSettings().volumetric == Render::VolumetricQuality::Low ?
				kVolumetricLowSlices : kVolumetricSlices, &volumetricConstants_))
			return;
		// The field's haze scales the air's density for the sun and the lamps.
		volumetricConstants_.sunlight[3] *= std::max(environmentLighting_.haze, 0.0f) *
			(1.0f + kMistShafts * std::max(environmentLighting_.mist, 0.0f));
		const unsigned int lamps = SelectVolumetricLamps(volumetricLamps_, frameCamera_, frameCameraPosition_,
			environmentLighting_.enabled ? environmentLighting_.lampRadiance : 0.0f,
			&volumetricConstants_);
		// Lamps with a point-shadow map this frame cast their shadows into the air.
		if(pointShadowFrameActive_ && pointShadowAtlas_.Ready())
		{
			volumetricConstants_.froxel[2] = kPointShadowNearPlane;
			volumetricConstants_.froxel[3] = pointShadowAtlas_.TexelSize();
			for(unsigned int lamp = 0; lamp < lamps; ++lamp)
				for(unsigned int slot = 0; slot < kPointShadowLightCount; ++slot)
				{
					const auto &resident = pointShadowCache_.Slots()[slot];
					if(!resident.occupied || !resident.valid || resident.strength <= 0 ||
						!SamePointShadowLight(resident.light.positionRange, volumetricConstants_.lampPositionRange[lamp]))
						continue;
					volumetricConstants_.lampShadow[lamp][0] = static_cast<float>(slot + 1);
					volumetricConstants_.lampShadow[lamp][1] = resident.strength;
					volumetricConstants_.lampShadow[lamp][2] = resident.light.positionRange[3];
					break;
				}
		}
		volumetricFrame_ = sun || lamps > 0;
	}

	void ModernRenderSystem::RequestWorldViewEffects()
	{
		worldViewRequested_ = true;
	}

	void ModernRenderSystem::ResolveTemporalFrame()
	{
		if(temporalFrameResolved_)
			return;
		temporalFrameResolved_ = true;
		const bool world = worldViewRequested_ && screenSpaceFrameActive_ && frameCameraValid_;
		temporalFrameActive_ = world && temporal_.Ready();
		motionFrameActive_ = world && (temporal_.Ready() || motionBlur_.Ready());
		temporalJitter_[0] = temporalJitter_[1] = 0.0f;
		if(temporalFrameActive_)
			TemporalJitter(temporalPhase_++, sceneWidth_, sceneHeight_, temporalJitter_);
	}

	void ModernRenderSystem::RecordInstancePose(const ModernActorResources &resource, const void *instance,
		ActorShadowSubmission &submission)
	{
		if(!instance || !screenSpaceFrameActive_ || !(temporal_.Ready() || motionBlur_.Ready()) ||
			!submission.paletteCount)
			return;
		const InstanceKey key{&resource, instance};
		const float *palette = shadowPaletteData_.data() + submission.paletteOffset;
		// A key drawn twice in one frame belongs to no single instance.
		const auto [current, inserted] = currentPoses_.try_emplace(key);
		if(!inserted)
		{
			current->second.ambiguous = true;
			return;
		}
		current->second.palette.assign(palette, palette + submission.paletteCount);
		current->second.poseRevision = submission.poseRevision;
		std::copy(std::begin(submission.assetOrigin), std::end(submission.assetOrigin), current->second.origin);
		const auto previous = previousPoses_.find(key);
		if(previous == previousPoses_.end() || previous->second.ambiguous ||
			previous->second.palette.size() != submission.paletteCount)
			return;
		// The root bone's translation: a jump is a teleport or another instance.
		const auto &before = previous->second.palette;
		const float dx = palette[3] - before[3] + submission.assetOrigin[0] - previous->second.origin[0];
		const float dy = palette[7] - before[7] + submission.assetOrigin[1] - previous->second.origin[1];
		const float dz = palette[11] - before[11] + submission.assetOrigin[2] - previous->second.origin[2];
		if(!(dx * dx + dy * dy + dz * dz < kTemporalInstanceJump * kTemporalInstanceJump))
			return;
		submission.previousPaletteOffset = shadowPaletteData_.size();
		submission.previousPoseRevision = previous->second.poseRevision;
		submission.hasPreviousPalette = true;
		std::copy(std::begin(previous->second.origin), std::end(previous->second.origin), submission.previousOrigin);
		shadowPaletteData_.insert(shadowPaletteData_.end(), before.begin(), before.end());
	}

	ModernTextureHandle ModernRenderSystem::ResolveTemporalEffects(ModernTextureHandle &overlays)
	{
		ModernTextureHandle result{};
		overlays = {};
		// Volumetric light joins the scene before the temporal resolve, which
		// integrates its noise.
		frameMetrics_.Begin(GpuProfilePass::Resolve);
		auto scene = filterEffect_.ResolveScene(backend_.Context());
		// Overlays drawn into the scene after the world (HUD flushed for a
		// portrait, the portrait) take no world effects and no composition: the
		// world layer is composed alone and the overlays are shown over it.
		if(worldLayerCaptured_ && scene != ModernTextureHandle{})
		{
			overlays = filterEffect_.SeparateOverlays(backend_.Context());
			if(overlays != ModernTextureHandle{})
				result = scene = filterEffect_.WorldLayer();
		}
		frameMetrics_.End(GpuProfilePass::Resolve);
		if(volumetricFrame_ && scene != ModernTextureHandle{})
		{
			frameMetrics_.Begin(GpuProfilePass::Volumetric);
			const auto lit = volumetric_.Apply(backend_.Device(), backend_.Context(), scene, cameraDepth_.DepthView(),
				shadowMap_.DepthResources(), pointShadowAtlas_.Ready() ? pointShadowAtlas_.View() : ModernTextureHandle{},
				sceneWidth_, sceneHeight_, volumetricConstants_);
			frameMetrics_.End(GpuProfilePass::Volumetric);
			if(lit != ModernTextureHandle{})
				result = scene = lit;
		}
		// Depth of field also precedes the resolve, which integrates its rotating
		// sample spiral.
		DepthOfFieldShaderConstants focusConstants;
		if(DepthOfFieldFrame() && cameraDepthRendered_ && frameCameraValid_ && scene != ModernTextureHandle{} &&
			BuildDepthOfFieldConstants(frameCamera_, viewFocus_, sceneWidth_, sceneHeight_, temporalPhase_,
				temporalFrameActive_, &focusConstants))
		{
			frameMetrics_.Begin(GpuProfilePass::DepthOfField);
			const auto focused = depthOfField_.Apply(backend_.Device(), backend_.Context(), scene,
				cameraDepth_.DepthView(), sceneWidth_, sceneHeight_, DepthOfFieldTileSize(sceneHeight_), focusConstants);
			frameMetrics_.End(GpuProfilePass::DepthOfField);
			if(focused != ModernTextureHandle{})
				result = scene = focused;
		}
		const float dx = frameCameraPosition_[0] - previousCameraPosition_[0];
		const float dy = frameCameraPosition_[1] - previousCameraPosition_[1];
		const float dz = frameCameraPosition_[2] - previousCameraPosition_[2];
		// A cut or teleport has no meaningful history or motion.
		const bool continuous = previousCameraValid_ &&
			dx * dx + dy * dy + dz * dz < kTemporalCameraCut * kTemporalCameraCut;
		if(temporalFrameActive_ && cameraMotionValid_)
		{
			const bool history = temporalHistoryValid_ && continuous &&
				temporal_.Width() == outputWidth_ && temporal_.Height() == outputHeight_;
			TemporalShaderConstants constants;
			if(BuildTemporalConstants(frameCamera_, history ? previousCamera_ : frameCamera_, frameCameraPosition_,
				outputWidth_, outputHeight_, history, &constants, temporalJitter_, sceneWidth_, sceneHeight_))
			{
				frameMetrics_.Begin(GpuProfilePass::Temporal);
				const auto resolved = scene != ModernTextureHandle{} ? temporal_.Resolve(backend_.Device(),
					backend_.Context(), scene, cameraDepth_.MotionView(), cameraDepth_.DepthView(), outputWidth_,
					outputHeight_, constants) : ModernTextureHandle{};
				frameMetrics_.End(GpuProfilePass::Temporal);
				temporalHistoryValid_ = resolved != ModernTextureHandle{};
				if(temporalHistoryValid_)
					result = resolved;
			}
			else
				temporalHistoryValid_ = false;
		}
		else
			temporalHistoryValid_ = false;
		if(motionFrameActive_ && cameraMotionValid_ && continuous && motionBlur_.Ready())
		{
			MotionBlurShaderConstants constants;
			const auto color = result != ModernTextureHandle{} ? result : scene;
			// The resolved history has the output's size, the scene its own.
			const bool resolvedColor = temporalHistoryValid_ && color == result;
			const int width = resolvedColor ? outputWidth_ : sceneWidth_;
			const int height = resolvedColor ? outputHeight_ : sceneHeight_;
			if(color != ModernTextureHandle{} && BuildMotionBlurConstants(frameCamera_, previousCamera_,
				frameCameraPosition_, width, height, kMotionBlurShutter, temporalPhase_, &constants))
			{
				frameMetrics_.Begin(GpuProfilePass::MotionBlur);
				const auto blurred = motionBlur_.Apply(backend_.Device(), backend_.Context(), color,
					cameraDepth_.MotionView(), cameraDepth_.DepthView(), width, height,
					MotionBlurTileSize(height), constants);
				frameMetrics_.End(GpuProfilePass::MotionBlur);
				if(blurred != ModernTextureHandle{})
					result = blurred;
			}
		}
		previousCameraValid_ = frameCameraValid_;
		if(frameCameraValid_)
		{
			std::copy_n(frameCamera_, 16, previousCamera_);
			std::copy_n(frameCameraPosition_, 3, previousCameraPosition_);
		}
		previousPoses_.swap(currentPoses_);
		currentPoses_.clear();
		return result;
	}
}
