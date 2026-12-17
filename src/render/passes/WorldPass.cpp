#include "render/scene/RenderSystem.h"
#include "render/settings/GraphicsSettings.h"
#include "render/shared/EnvironmentLighting.h"
#include "render/shared/HdrComposition.h"
#include "render/shared/StageLightField.h"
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
		// Pixel lighting only runs for batches with selected local lights; unlit
		// batches keep the original vertex color/overflow interpolation.
		float PointLightingQuality()
		{
			return Render::CurrentGraphicsSettings().pixelPointLighting ? 1.0f : 0.0f;
		}
	}
	void ModernRenderSystem::UpdateSurfaceClock(DWORD renderTime)
	{
		if(surfaceClockSet_)
			return;
		const float now = static_cast<float>(renderTime % kSurfaceClockPeriodMilliseconds) / 1000.0f;
		surfaceClock_[1] = surfaceClockValid_ ? surfaceClock_[0] : now;
		surfaceClock_[0] = now;
		surfaceClockSet_ = surfaceClockValid_ = true;
	}

	void ModernRenderSystem::DrawMesh(const ModernStageResources &resource, const StageShaderConstants &constants,
			const FramePointLights &frameLights, DWORD renderTime, bool depthWriteEnabled, const LodView *lod)
	{
		++stageSubmissions_;
		if(const auto &field = resource.LightField();
			field && std::find(frameStageFields_.begin(), frameStageFields_.end(), field) == frameStageFields_.end())
			frameStageFields_.push_back(field);
		StageShaderConstants drawConstants = constants;
		drawConstants.pointLightParameters[1] = PointLightingQuality();
		UpdateSurfaceClock(renderTime);
		std::copy_n(surfaceClock_, 2, drawConstants.surfaceMotion + 2);
		PopulateDirectionalShadowConstants(&drawConstants);
		PopulateEnvironmentLighting(environmentLighting_, drawConstants);
		PopulateEnvironmentProbe(drawConstants);
		PopulatePointShadowConstants(&drawConstants);
		TagFrameView(drawConstants);
		CollectPointShadowLights(frameLights, constants);
		CollectVolumetricLamps(frameLights);
		worldFrameResources_.Capture(resource, textureCache_, drawConstants, frameLights,
			renderTime, depthWriteEnabled, shadowFrameActive_, pointShadowFrameActive_, lod);
		NoteIndirectReceiver(drawConstants);
		sceneCommands_.AddWorld(worldFrameResources_.Size() - 1);
		if(localCaptureFrame_)
			localResources_.Capture(resource, textureCache_, drawConstants, frameLights, renderTime, depthWriteEnabled);
		if((shadowFrameActive_ || pointShadowFrameActive_ || screenSpaceFrameActive_) && depthWriteEnabled)
		{
			stageShadowSubmissions_.push_back({
				shadowFrameResources_.Capture(resource, textureCache_, renderTime, lod ? lod->state : nullptr),
				constants.alphaRef, resource.Revision()});
			++stageShadowCasters_;
		}
		if(!sceneCaptureActive_)
			FlushWorld();
	}

	// Outdoors: the floor's authored light in linear terms, the tint of the
	// whole character as the stage's vertex light tints the stage (Etervale's
	// PristonStageLightField). Elsewhere the share of the ambient it shows.
	float ModernRenderSystem::FloorAmbientShare(const float worldAnchor[3]) const
	{
		const bool photometric = environmentLighting_.enabled;
		for(const auto *fields : {&frameStageFields_, &previousStageFields_})
			for(const auto &field : *fields)
			{
				float value = 0.0f;
				if(photometric && field->FloorLight(worldAnchor, &value))
					return SrgbToLinear(std::clamp(value, kStageFloorMinimumShare, 1.0f));
				if(!photometric && field->AmbientShare(worldAnchor, &value))
					return value;
			}
		return 0.0f;
	}

	void ModernRenderSystem::DrawMesh(const ModernActorResources &resource, const StageShaderConstants &constants,
			const FramePointLights &frameLights, const float worldAnchor[3],
			DWORD renderTime, bool depthWriteEnabled, bool backdrop, const ActorMaterialOverlay& overlay,
			std::optional<BlendMode> blend, const LodView *lod, const void *instance)
	{
		++actorSubmissions_;
		Profiling::CpuDurationScope captureTime(frameMetrics_.Enabled() ? &actorCaptureMs_ : nullptr);
		StageShaderConstants drawConstants = constants;
		drawConstants.pointLightParameters[1] = PointLightingQuality();
		UpdateSurfaceClock(renderTime);
		std::copy_n(surfaceClock_, 2, drawConstants.surfaceMotion + 2);
		PopulateDirectionalShadowConstants(&drawConstants, !backdrop);
		PopulateEnvironmentLighting(environmentLighting_, drawConstants, !backdrop);
		if(!backdrop) PopulateEnvironmentProbe(drawConstants);
		if(!backdrop && worldAnchor) drawConstants.actorMaterialParameters[1] = FloorAmbientShare(worldAnchor);
		if(!backdrop) drawConstants.actorMaterialParameters[2] = 1.0f;
		PopulatePointShadowConstants(&drawConstants, !backdrop);
		if(!backdrop) TagFrameView(drawConstants);
		if(!backdrop) CollectPointShadowLights(frameLights, constants);
		if(!backdrop) CollectVolumetricLamps(frameLights);
		const auto overlayTexture = overlay.texture
			? textureCache_.LoadLinear(backend_.Device(), backend_.Context(), overlay.texture)
			: ModernTextureHandle{};
		worldFrameResources_.Capture(resource, textureCache_, drawConstants, frameLights,
			worldAnchor, renderTime, depthWriteEnabled, shadowFrameActive_ && !backdrop,
			pointShadowFrameActive_ && !backdrop, overlayTexture, overlay.uvOffset, blend,
			backdrop ? nullptr : lod);
		NoteIndirectReceiver(drawConstants);
		// Rigid props join the local probe's world; skinned characters move.
		if(localCaptureFrame_ && !backdrop && !resource.IsSkinned())
			localResources_.Capture(resource, textureCache_, drawConstants, frameLights, worldAnchor, renderTime,
				depthWriteEnabled, false, false, overlayTexture, overlay.uvOffset, blend);
		if(backdrop && environmentProbes_[0].Ready())
			environmentResources_.Capture(resource, textureCache_, drawConstants, frameLights,
				worldAnchor, renderTime, depthWriteEnabled, false, false, overlayTexture, overlay.uvOffset, blend);
		sceneCommands_.AddWorld(worldFrameResources_.Size() - 1);
		if(!backdrop && ActorPassCastsShadow(constants))
			CaptureActorShadowSubmission(resource, worldAnchor, renderTime,
				constants.alphaRef, blend, lod ? lod->state : nullptr, instance);
		if(!sceneCaptureActive_)
			FlushWorld();
	}

	bool ModernRenderSystem::UploadStageResources(ModernStageResources &resource, const StageMesh &mesh)
	{
		return resource.Upload(backend_.Device(), backend_.Context(), mesh, &textureCache_);
	}

	bool ModernRenderSystem::UpdateStageIndices(ModernStageResources &resource, const StageMesh &mesh)
	{
		return resource.UpdateIndices(backend_.Device(), mesh);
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

	bool ModernRenderSystem::UpdateStageTextures(ModernStageResources &resource, DWORD renderTime)
	{
		return resource.UpdateTextures(backend_.Device(), backend_.Context(), &textureCache_, renderTime);
	}

	bool ModernRenderSystem::UpdateActorResources(
			ModernActorResources &resource,
			ActorFrameMesh &source,
			const smLib3d::Pose &pose,
			const POINT3D &lightDirection,
			double presentationScale,
			DWORD renderTime,
			ActorInstancePalette *instance)
	{
		Profiling::CpuDurationScope prepareTime(frameMetrics_.Enabled() ? &actorPrepareMs_ : nullptr);
		return resource.UpdateAsset(backend_.Device(), backend_.Context(), source, pose,
			lightDirection, presentationScale, renderTime, &textureCache_, instance);
	}

	bool ModernRenderSystem::UpdateActorTextures(ModernActorResources &resource, DWORD renderTime)
	{
		return resource.UpdateTextures(backend_.Device(), backend_.Context(), &textureCache_, renderTime);
	}


	bool ModernRenderSystem::PreloadTexture(const Priston::Render::TextureReference *texture, const void *owner)
	{
		return textureCache_.LoadLinear(backend_.Device(), backend_.Context(), texture, owner) != 0;
	}

	void ModernRenderSystem::FinishAssetTextures()
	{
		textureCache_.FinishPreparedTextures(backend_.Device());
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
		const auto reads = ClassifyAssetTextureReads(asset);
		for (const auto &material : asset.materials)
		{
			if (!material.enabled) continue;
			for (const auto &binding : material.textures)
				load(binding.texture, ResolveAssetTextureUsage(material, binding.semantic, binding.channel, binding.texture, reads));
			for (const auto frame : material.animationTextures)
				load(frame, ResolveAssetTextureUsage(material, smLib3d::TextureSemantic::BaseColor, 0, frame, reads));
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
