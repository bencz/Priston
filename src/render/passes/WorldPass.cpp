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
			DWORD renderTime, bool depthWriteEnabled, bool backdrop, const ActorMaterialOverlay& overlay,
			std::optional<BlendMode> blend)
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
			pointShadowFrameActive_ && !backdrop, overlayTexture, overlay.uvOffset, blend);
		sceneCommands_.AddWorld(worldFrameResources_.Size() - 1);
		if(!backdrop && ActorPassCastsShadow(constants))
			CaptureActorShadowSubmission(resource, worldAnchor, renderTime,
				constants.alphaRef, blend);
		if(!sceneCaptureActive_)
			FlushWorld();
	}

	bool ModernRenderSystem::UploadStageResources(ModernStageResources &resource, const StageMesh &mesh)
	{
		return resource.Upload(backend_.Device(), backend_.Context(), mesh, &textureCache_);
	}

	bool ModernRenderSystem::UpdateDynamicResources(ModernActorResources &resource, const ActorFrameMesh &mesh, DWORD renderTime)
	{
		Profiling::CpuDurationScope prepareTime(frameMetrics_.Enabled() ? &actorPrepareMs_ : nullptr);
		return resource.UpdateDynamic(backend_.Device(), backend_.Context(), mesh, renderTime, &textureCache_);
	}

	bool ModernRenderSystem::UpdateDeformedResources(ModernActorResources &resource, const ActorFrameMesh &mesh, DWORD renderTime, bool deformationChanged)
	{
		Profiling::CpuDurationScope prepareTime(frameMetrics_.Enabled() ? &actorPrepareMs_ : nullptr);
		return resource.UpdateDeformed(backend_.Device(), backend_.Context(), mesh, renderTime, &textureCache_, deformationChanged);
	}

	bool ModernRenderSystem::UpdateStageTextures(ModernStageResources &resource, DWORD renderTime, bool loadAllPending)
	{
		return resource.UpdateTextures(backend_.Device(), backend_.Context(), &textureCache_, renderTime, loadAllPending);
	}

	bool ModernRenderSystem::UpdateActorResources(
			ModernActorResources &resource,
			ActorFrameMesh &source,
			const smLib3d::Pose &pose,
			const POINT3D &lightDirection,
			double presentationScale,
			DWORD renderTime)
	{
		Profiling::CpuDurationScope prepareTime(frameMetrics_.Enabled() ? &actorPrepareMs_ : nullptr);
		return resource.UpdateAsset(backend_.Device(), backend_.Context(), source, pose,
			lightDirection, presentationScale, renderTime, &textureCache_);
	}

	bool ModernRenderSystem::UpdateActorTextures(ModernActorResources &resource, DWORD renderTime)
	{
		return resource.UpdateTextures(backend_.Device(), backend_.Context(), &textureCache_, renderTime);
	}


	bool ModernRenderSystem::PreloadTexture(const Priston::Render::TextureReference *texture, const void *owner)
	{
		return textureCache_.LoadLinear(backend_.Device(), backend_.Context(), texture, owner) != 0;
	}

	bool ModernRenderSystem::PreloadAssetTextures(const smLib3d::Model &model,
		const std::filesystem::path &directory, const void *owner)
	{
		const auto &asset = model.Data();
		std::vector<unsigned char> requested(asset.textures.size());
		bool ready = true;
		const auto load = [&](smLib3d::Index index, AssetTextureUsage usage) {
			if (index == smLib3d::NoIndex) return;
			const auto bit = 1u << static_cast<unsigned>(usage);
			if (requested[index] & bit) return;
			requested[index] |= bit;
			if (!textureCache_.LoadAsset(backend_.Device(), backend_.Context(),
				asset.textures[index], directory, usage, owner)) ready = false;
		};
		for (const auto &material : asset.materials)
		{
			if (!material.enabled) continue;
			const auto shading = static_cast<ShadingModel>(material.model);
			for (const auto &binding : material.textures)
				load(binding.texture, ResolveAssetTextureUsage(shading, binding.semantic));
			for (const auto frame : material.animationTextures)
				load(frame, ResolveAssetTextureUsage(shading, smLib3d::TextureSemantic::BaseColor));
		}
		return ready;
	}

	void ModernRenderSystem::ReleaseTextureOwner(const void *owner)
	{
		textureCache_.ReleaseOwner(owner);
	}

	void ModernRenderSystem::ReloadTextures()
	{
		textureCache_.Clear();
	}
}
}
