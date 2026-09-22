#include "render/scene/RenderSystem.h"
#include "render/passes/LightingQuality.h"
#include "render/shared/EnvironmentLighting.h"
#include "render/profiling/CpuDurationScope.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace Priston
{
namespace Render
{
	namespace
	{
		float PointLightingQuality()
		{
			static const float quality = ParsePointLightingQuality(std::getenv("PRISTON_POINT_LIGHTING"));
			return quality;
		}
	}
	void ModernRenderSystem::DrawMesh(const ModernStageResources &resource, const StageShaderConstants &constants,
			const FramePointLights &frameLights, DWORD renderTime, bool depthWriteEnabled)
	{
		++stageSubmissions_;
		StageShaderConstants drawConstants = constants;
		drawConstants.pointLightParameters[1] = PointLightingQuality();
		PopulateDirectionalShadowConstants(&drawConstants);
		PopulateEnvironmentLighting(environmentLighting_, drawConstants);
		PopulatePointShadowConstants(&drawConstants);
		CollectPointShadowLights(frameLights, constants);
		worldFrameResources_.Capture(resource, textureCache_, drawConstants, frameLights,
			renderTime, depthWriteEnabled, shadowFrameActive_, pointShadowFrameActive_);
		sceneCommands_.AddWorld(worldFrameResources_.Size() - 1);
		if((shadowFrameActive_ || pointShadowFrameActive_) && depthWriteEnabled)
		{
			stageShadowSubmissions_.push_back({
				shadowFrameResources_.Capture(resource, textureCache_, renderTime), constants.alphaRef});
			++stageShadowCasters_;
		}
		if(!sceneCaptureActive_)
			FlushWorld();
	}

	void ModernRenderSystem::DrawMesh(const ModernActorResources &resource, const StageShaderConstants &constants,
			const FramePointLights &frameLights, const float worldAnchor[3],
			DWORD renderTime, bool depthWriteEnabled, bool backdrop, const ActorMaterialOverlay& overlay)
	{
		++actorSubmissions_;
		Profiling::CpuDurationScope captureTime(frameMetrics_.Enabled() ? &actorCaptureMs_ : nullptr);
		StageShaderConstants drawConstants = constants;
		drawConstants.pointLightParameters[1] = PointLightingQuality();
		PopulateDirectionalShadowConstants(&drawConstants, !backdrop);
		PopulateEnvironmentLighting(environmentLighting_, drawConstants, !backdrop);
		PopulatePointShadowConstants(&drawConstants, !backdrop);
		if(!backdrop) CollectPointShadowLights(frameLights, constants);
		const auto overlayTexture = overlay.texture
			? textureCache_.LoadLinear(backend_.Device(), backend_.Context(), overlay.texture)
			: ModernTextureHandle{};
		worldFrameResources_.Capture(resource, textureCache_, drawConstants, frameLights,
			worldAnchor, renderTime, depthWriteEnabled, shadowFrameActive_ && !backdrop,
			pointShadowFrameActive_ && !backdrop, overlayTexture, overlay.uvOffset);
		sceneCommands_.AddWorld(worldFrameResources_.Size() - 1);
		if(!backdrop && ActorPassCastsShadow(constants))
			CaptureActorShadowSubmission(resource, worldAnchor, renderTime,
				constants.alphaRef);
		if(!sceneCaptureActive_)
			FlushWorld();
	}

	bool ModernRenderSystem::UploadStageResources(ModernStageResources &resource, const StageMesh &mesh)
	{
		return resource.Upload(backend_.Device(), backend_.Context(), mesh, &textureCache_);
	}

	bool ModernRenderSystem::UpdateDeformedResources(ModernActorResources &resource, const ActorFrameMesh &mesh, DWORD renderTime)
	{
		Profiling::CpuDurationScope prepareTime(frameMetrics_.Enabled() ? &actorPrepareMs_ : nullptr);
		return resource.UpdateDeformed(backend_.Device(), backend_.Context(), mesh, renderTime, &textureCache_);
	}

	bool ModernRenderSystem::UpdateStageTextures(ModernStageResources &resource, DWORD renderTime, bool loadAllPending)
	{
		return resource.UpdateTextures(backend_.Device(), backend_.Context(), &textureCache_, renderTime, loadAllPending);
	}

	bool ModernRenderSystem::UpdateActorResources(
			ModernActorResources &resource,
			smPAT3D &pattern,
			const PatternObjectSelection &selection,
			const POINT3D &position,
			const POINT3D &angle,
			const POINT3D &lightDirection,
			float renderScale,
			SMotionStEndInfo *frameInfo,
			smPAT3D *talkPattern,
			DWORD renderTime)
	{
		resource.SetRenderScale(renderScale);
		Profiling::CpuDurationScope prepareTime(frameMetrics_.Enabled() ? &actorPrepareMs_ : nullptr);
		return resource.Update(backend_.Device(), backend_.Context(), pattern, selection, position, angle,
			lightDirection, frameInfo, talkPattern, renderTime, &textureCache_);
	}

	bool ModernRenderSystem::UpdateStageObjectResources(ModernActorResources &resource,
			smSTAGE_OBJ3D &stageObject, const POINT3D &lightDirection,
			float renderScale, DWORD renderTime)
	{
		resource.SetRenderScale(renderScale);
		Profiling::CpuDurationScope prepareTime(frameMetrics_.Enabled() ? &actorPrepareMs_ : nullptr);
		return resource.UpdateStageObject(backend_.Device(), backend_.Context(),
			stageObject, lightDirection, renderTime, &textureCache_);
	}

	bool ModernRenderSystem::PreloadTexture(const smTEXTUREHANDLE *texture, const void *owner)
	{
		return textureCache_.LoadLinear(backend_.Device(), backend_.Context(), texture, owner) != 0;
	}

	void ModernRenderSystem::ReloadTextures()
	{
		textureCache_.Clear();
	}
}
}
