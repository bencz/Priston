#include "render/scene/RenderSystem.h"
#include "render/shared/AmbientOcclusion.h"
#include "render/shared/TemporalAntialiasing.h"

#include <algorithm>

namespace Priston::Render
{
	void ModernRenderSystem::CompleteWorld()
	{
		if(worldCompleted_)
			return;
		worldCompleted_ = true;
		// A prior clear/UI/texture barrier may already have drawn color with the
		// previous shadow maps. Never replace those maps halfway through its scene.
		if(sceneCaptureActive_ && sceneReplaySegments_ == 0)
		{
			UpdateCameraDepth(true);
			UpdatePointShadows();
			UpdateDirectionalShadows();
			currentWorldShadows_ = DirectionalShadowsReady();
			PrepareVolumetricLight();
			currentPointShadows_ = pointShadowFrameActive_;
		}
		// Later draws (effects, portraits) take neither occlusion nor jitter.
		screenSpaceFrameActive_ = false;
		FlushWorld();
		worldReplayed_ = true;
		SetDirectionalShadowFrame(nullptr);
		SetPointShadowFocus(nullptr);
		SetEnvironmentLightingFrame(nullptr);
	}

	void ModernRenderSystem::ReplayWorldSnapshot(std::size_t index)
	{
		const auto &snapshot = worldFrameResources_.Get(index);
		StageShaderConstants constants = snapshot.constants;
		constants.outputParameters[0] = filterEffect_.SceneLinear() ? 1.0f : 0.0f;
		if(currentWorldShadows_ && snapshot.receiveDirectionalShadow)
			PopulateDirectionalShadowConstants(&constants);
		if(currentPointShadows_ && snapshot.receivePointShadow)
			PopulatePointShadowConstants(&constants);
		if(screenReflectionFrame_ && constants.ambientOcclusion[0] > 0.5f)
		{
			constants.screenReflection[0] = 1.0f;
			constants.screenReflection[1] = kScreenReflectionDistance;
			constants.screenReflection[2] = kScreenReflectionThickness;
			constants.screenReflection[3] = kScreenReflectionRoughness;
			ViewDepthParameters(frameCamera_, constants.screenDepth);
			constants.screenDepth[3] = static_cast<float>(temporalPhase_ % kTemporalJitterPhases);
			std::copy_n(previousCamera_, 16, constants.previousViewProjection);
		}
		if(temporalFrameActive_ && constants.ambientOcclusion[0] > 0.5f)
		{
			constants.outputParameters[1] = kTemporalTextureBias;
			constants.outputParameters[2] = temporalJitter_[0];
			constants.outputParameters[3] = temporalJitter_[1];
		}
		if(worldViewRequested_ && constants.ambientOcclusion[0] > 0.5f)
			PopulateLocalProbe(constants);
		else
			std::fill(std::begin(constants.localProbeCenter), std::end(constants.localProbeCenter), 0.0f);
		if(constants.ambientOcclusion[0] > 0.5f)
			constants.fogParameters[3] = 1.0f - std::clamp(environmentLighting_.haze, 0.0f, 1.0f);
		PopulateAmbientOcclusion(constants);
		const auto draw = [&]
		{
			if(snapshot.skinnedGeometry)
				stageRenderer_.DrawSkinned(backend_.Context(),
					*snapshot.skinnedGeometry,
					snapshot.batches, snapshot.palette.data(), snapshot.normalMatrices.data(),
					static_cast<int>(snapshot.normalMatrices.size()), constants,
					snapshot.lights, snapshot.worldAnchor, snapshot.depthWrite, &snapshot.textures,
					snapshot.poseRevision);
			else
				stageRenderer_.Draw(backend_.Context(), snapshot.mesh, constants,
					snapshot.lights, snapshot.batches, snapshot.depthWrite, &snapshot.textures);
		};
		if(constants.actorOutlineOffset[3] > 0.5f)
		{
			const auto baseConstants = constants;
			constants.environmentAmbient[3] = 0;
			constants.pointLightParameters[1] = 0; // The authored underlay uses vertex diffuse.
			constants.shadowParameters[0] = constants.shadowParameters[3] = 0;
			constants.pointShadowParameters[0] = 0;
			draw();
			constants = baseConstants;
			constants.actorOutlineOffset[3] = 0;
		}
		draw();
	}

	void ModernRenderSystem::FlushWorld()
	{
		if(sceneCommands_.Entries().empty())
			return;
		// Begin only at the first scene replay, so early shadow work is not counted
		// inside the World timing interval. Later segments share that interval.
		frameMetrics_.Begin(GpuProfilePass::World);
		ResolveTemporalFrame();
		++sceneReplaySegments_;
		sceneReplayedCommands_ += sceneCommands_.Entries().size();
		sceneCapturedVertexBytes_ += sceneCommands_.VertexBytes();
		bool projectedPass = false, screenPass = false;
		const bool sceneLinear = filterEffect_.SceneLinear();
		projectedPrimitiveRenderer_.SetSceneLinear(sceneLinear);
		int screenWidth = 0, screenHeight = 0;
		const auto endScreen = [&]
		{
			if(screenPass) uiRenderer_.End(backend_.Context());
			screenPass = false;
		};
		for(const auto &entry : sceneCommands_.Entries())
		{
			if(entry.kind != SceneCommands::Kind::Screen)
				endScreen();
			if(projectedPass != (entry.kind == SceneCommands::Kind::Projected))
			{
				if(projectedPass) projectedPrimitiveRenderer_.EndPass(backend_.Context());
				else projectedPrimitiveRenderer_.BeginPass();
				projectedPass = !projectedPass;
			}
			switch(entry.kind)
			{
			case SceneCommands::Kind::World:
			{
				// A draw through another camera (a portrait) is an overlay.
				const auto &constants = worldFrameResources_.Get(entry.index).constants;
				if(worldReplayed_ && !(frameCameraValid_ &&
					std::equal(frameCameraPosition_, frameCameraPosition_ + 3, constants.cameraPosition) &&
					SameCameraView(frameCamera_, constants.worldViewProjection, frameCameraPosition_)))
					CaptureWorldLayer();
				ReplayWorldSnapshot(entry.index);
				break;
			}
			case SceneCommands::Kind::Screen:
			{
				const auto &command = sceneCommands_.GetScreen(entry.index);
				if(!screenPass || screenWidth != command.width || screenHeight != command.height)
				{
					endScreen();
					uiRenderer_.Begin(backend_.Context(), command.width, command.height, sceneLinear);
					screenPass = true;
					screenWidth = command.width;
					screenHeight = command.height;
				}
				uiRenderer_.SetBlendMode(command.blend);
				uiRenderer_.SetDepthMode(command.depth);
				uiRenderer_.SetSamplingMode(command.sampling);
				uiRenderer_.SetAddressMode(command.addressU, command.addressV);
				uiRenderer_.SetAlphaRef(command.alphaRef);
				uiRenderer_.DrawTriangles(sceneCommands_.Vertices(command), command.count, command.texture);
				break;
			}
			case SceneCommands::Kind::Projected:
			{
				const auto &command = sceneCommands_.GetProjected(entry.index);
				projectedPrimitiveRenderer_.Draw(backend_.Context(), sceneCommands_.Vertices(command),
					command.count, command.textures, command.state, command.blend, command.depth,
					command.alphaRef, command.width, command.height);
				break;
			}
			case SceneCommands::Kind::ClearDepth:
				if(worldReplayed_)
					CaptureWorldLayer();
				filterEffect_.ClearDepth(backend_.Context());
				break;
			case SceneCommands::Kind::Visibility:
				projectedPrimitiveRenderer_.IssueDepthVisibility(backend_.Context(),
					sceneCommands_.GetVisibility(entry.index));
				break;
			case SceneCommands::Kind::Scissor:
			{
				const auto &command = sceneCommands_.GetScissor(entry.index);
				backend_.SetScissorRect(command.enabled, command.left, command.top, command.right, command.bottom);
				break;
			}
			}
		}
		endScreen();
		if(projectedPass)
			projectedPrimitiveRenderer_.EndPass(backend_.Context());
		sceneCommands_.Clear();
		worldFrameResources_.Clear();
	}
}
