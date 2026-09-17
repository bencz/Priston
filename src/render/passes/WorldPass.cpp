#include "render/scene/RenderSystem.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace Priston
{
namespace Render
{
	void ModernRenderSystem::DrawMesh(const ModernStageResources &resource, const StageShaderConstants &constants,
			const FramePointLights &frameLights, DWORD renderTime, bool depthWriteEnabled)
	{
		++stageSubmissions_;
		StageShaderConstants drawConstants = constants;
		PopulateDirectionalShadowConstants(&drawConstants);
		stageRenderer_.Draw(backend_.Context(), resource.Mesh(), drawConstants, frameLights, renderTime,
			depthWriteEnabled, &resource.BatchTextures());
		if(shadowFrameActive_ && depthWriteEnabled)
		{
			stageShadowSubmissions_.push_back({
				shadowFrameResources_.Capture(resource, textureCache_, renderTime), constants.alphaRef});
			++stageShadowCasters_;
		}
	}

	void ModernRenderSystem::DrawMesh(const ModernActorResources &resource, const StageShaderConstants &constants,
			const FramePointLights &frameLights, const float worldAnchor[3],
			DWORD renderTime, bool depthWriteEnabled, bool backdrop)
	{
		++actorSubmissions_;
		StageShaderConstants drawConstants = constants;
		PopulateDirectionalShadowConstants(&drawConstants, !backdrop);
		// Animated actors use the GPU-skinned path (static geometry + per-frame
		// bone and lighting palettes); other actor resources keep the CPU-built
		// mesh path. Both backends resolve through this shared contract.
		if(resource.IsSkinned())
		{
			stageRenderer_.DrawSkinned(
				backend_.Context(),
#if defined(PRISTON_RENDER_OPENGL)
				resource.SkinnedVertexArray(),
#else
				resource.SkinnedVertexBuffer(),
				resource.SkinnedIndexBuffer(),
#endif
				resource.SkinnedBatches(),
				resource.PaletteData(),
				resource.BoneLightingData(),
				resource.BoneCount(),
				drawConstants,
				frameLights,
				worldAnchor,
				renderTime,
				depthWriteEnabled,
				&resource.BatchTextures());
			// The legacy ZWRITE flag describes color-pass compositing. It is not a
			// physical shadow-caster flag: character/equipment rendering can inherit
			// ZWRITE=FALSE from a preceding compatibility pass even though this is the
			// actor's solid presentation. TestEngine redraws actors in its depth pass
			// independently of that state. Preserve the same contract here and reject
			// the explicitly faded copies through their signed alpha adjustment.
			if(!backdrop && ActorPassCastsDirectionalShadow(constants))
				CaptureActorShadowSubmission(resource, worldAnchor, renderTime,
					constants.alphaRef);
			return;
		}
		stageRenderer_.Draw(backend_.Context(), resource.Mesh(), drawConstants, frameLights, renderTime,
			depthWriteEnabled, &resource.BatchTextures());
		if(!backdrop && ActorPassCastsDirectionalShadow(constants))
			CaptureActorShadowSubmission(resource, worldAnchor, renderTime,
				constants.alphaRef);
	}

	bool ModernRenderSystem::UploadStageResources(ModernStageResources &resource, const StageMesh &mesh)
	{
		return resource.Upload(backend_.Device(), backend_.Context(), mesh, &textureCache_);
	}

	bool ModernRenderSystem::UpdateDeformedResources(ModernActorResources &resource, const ActorFrameMesh &mesh, DWORD renderTime)
	{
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
		return resource.Update(backend_.Device(), backend_.Context(), pattern, selection, position, angle,
			lightDirection, frameInfo, talkPattern, renderTime, &textureCache_);
	}

	bool ModernRenderSystem::UpdateStageObjectResources(ModernActorResources &resource,
			smSTAGE_OBJ3D &stageObject, const POINT3D &lightDirection,
			float renderScale, DWORD renderTime)
	{
		resource.SetRenderScale(renderScale);
		return resource.UpdateStageObject(backend_.Device(), backend_.Context(),
			stageObject, lightDirection, renderTime, &textureCache_);
	}

	bool ModernRenderSystem::PreloadTexture(const smTEXTUREHANDLE *texture, const void *owner)
	{
#if defined(PRISTON_RENDER_OPENGL)
		return textureCache_.Load(backend_.Device(), backend_.Context(), texture, false, owner) != 0;
#else
		return textureCache_.Load(backend_.Device(), backend_.Context(), texture, owner) != 0;
#endif
	}

	void ModernRenderSystem::ReloadTextures()
	{
		textureCache_.Clear();
	}
}
}
