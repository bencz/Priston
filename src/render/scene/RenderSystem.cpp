#include "render/scene/RenderSystem.h"
#include "render/scene/FrameUploadBudget.h"
#include "render/shared/TemporalAntialiasing.h"
#include "render/settings/GraphicsSettings.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>
#include "core/diagnostics/Log.h"

namespace Priston
{
namespace Render
{
	bool ModernRenderSystem::Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync,
		unsigned int multisampleLimit)
	{
		renderingFailed_ = false;
		if(!backend_.Initialize(window, width, height, vsync, multisampleLimit))
			return false;
		Render::SetRayTracingSupported(backend_.Device()->Info().rayQuery);
		smSetViewportSize(width, height);
		if(!stageRenderer_.Initialize(backend_.Device()) ||
		   !filterEffect_.Initialize(backend_.Device(), 8) ||
		   !projectedPrimitiveRenderer_.Initialize(backend_.Device()))
		{
			Shutdown();
			return false;
		}
		filterEffect_.SetColorGrading(backend_.Device(), LoadColorGradingStrip(kColorGradingStripPath));
		filterEffect_.SetPassTimer(&frameMetrics_);
		// Optional shadow targets are allocated by their pass at first use, not
		// for login/UI-only sessions or disabled shadow/vertex-lighting settings.
		if(!uiRenderer_.Initialize(backend_.Device()))
		{
			Shutdown();
			return false;
		}
		sceneSampleLimit_ = std::clamp(multisampleLimit, 1u, 8u);
		sampleGovernor_ = {};
		videoMemory_ = {};
		sceneSampleCap_ = 0;
		videoMemoryChecked_ = {};
		governorEpoch_ = std::chrono::steady_clock::now();
		// Without its resources physically based materials keep a uniform ambient.
		if(environmentProbes_[0].Initialize(backend_.Device()))
		{
			environmentProbes_[1].Initialize(backend_.Device());
			stageRenderer_.SetEnvironmentProbe(&environmentProbes_[0]);
		}
		// Without its tables a sky backdrop keeps its painted dome.
		atmosphere_.Initialize(backend_.Device());
		// Without its buffers the scene shows no rain.
		rain_.Initialize(backend_.Device());
		appliedSettingsRevision_ = ~0u;
		ApplyGraphicsSettings();
		frameMetrics_.Initialize(backend_);
		return true;
	}

	void ModernRenderSystem::Shutdown()
	{
		diagnostics_ = {};
		diagnosticsPresentEnd_ = {};
		frameStageFields_.clear();
		previousStageFields_.clear();
		frameMetrics_.Shutdown();
		stageRenderer_.SetShadowTextures(nullptr);
		stageRenderer_.SetPointShadowTexture(nullptr);
		stageRenderer_.SetEnvironmentProbe(nullptr);
		stageRenderer_.SetSceneOcclusionTextures({}, {});
		stageRenderer_.SetSkyTextures(nullptr, nullptr, VK_NULL_HANDLE, nullptr, VK_NULL_HANDLE, nullptr);
		atmosphere_.Shutdown();
		atmosphereValid_ = false;
		rain_.Shutdown();
		ambientOcclusion_.Shutdown();
		temporal_.Shutdown();
		motionBlur_.Shutdown();
		volumetric_.Shutdown();
		depthOfField_.Shutdown();
		volumetricFrame_ = cameraDepthRendered_ = viewFocusValid_ = false;
		worldReplayed_ = worldLayerCaptured_ = false;
		stageRenderer_.SetLocalProbe(nullptr);
		localProbes_[0].Shutdown();
		localProbes_[1].Shutdown();
		localResources_.Clear();
		localValid_ = localCapturing_ = localCaptureFrame_ = localTargetValid_ = shadowFocusSeen_ = false;
		localCurrent_ = localFace_ = 0;
		cameraDepth_.Shutdown();
		screenSpaceFrameActive_ = frameCameraValid_ = cameraDepthDone_ = cameraMotionValid_ = false;
		screenReflectionFrame_ = false;
		stageRenderer_.SetScreenReflectionTextures({}, {});
		worldViewRequested_ = temporalFrameResolved_ = temporalFrameActive_ = temporalHistoryValid_ = false;
		motionFrameActive_ = false;
		previousCameraValid_ = false;
		poseHistory_.Clear();
		currentAmbientOcclusion_ = resolvedAmbientOcclusion_ = resolvedContactShadows_ = resolvedIndirectLight_ = false;
		environmentResources_.Clear();
		environmentProbes_[0].Shutdown();
		environmentProbes_[1].Shutdown();
		environmentProbeValid_ = environmentCapturing_ = false;
		environmentCurrent_ = environmentFace_ = 0;
		environmentSignature_ = 0;
		pointShadowAtlas_.Shutdown();
		pointShadowAllocationAttempted_ = false;
		pointShadowCandidates_.count = 0;
		pointShadowCache_ = {};
		pointShadowUpdateTime_ = {};
		pointShadowFrameActive_ = pendingPointShadows_ = currentPointShadows_ = false;
		stageRenderer_.SetRayScene(nullptr);
		rayScene_.Shutdown();
		shadowMap_.Shutdown();
		directionalShadowAllocationAttempted_ = false;
		stageShadowSubmissions_.clear();
		actorShadowSubmissions_.clear();
		shadowPaletteData_.clear();
		shadowFrameResources_.Clear();
		worldFrameResources_.Clear();
		sceneCommands_.Clear();
		sceneCaptureActive_ = false;
		worldCompleted_ = false;
		currentWorldShadows_ = false;
		shadowFrameActive_ = false;
		environmentLighting_ = {};
		pendingShadowFrameValid_ = false;
		for(auto &state : shadowSnapStates_)
			state = {};
		for(bool &valid : shadowCascadeValid_)
			valid = false;
		visibilityFades_.clear();
		renderFrameIndex_ = 0;
		uiTextureCache_.Clear();
		uiRenderer_.Shutdown();
		projectedPrimitiveRenderer_.Shutdown();
		uiTextures_.clear();
		uiTextureIds_.clear();
		if(++uiTextureGeneration_ == 0)
			uiTextureGeneration_ = 1;
		pendingUi_.Clear();
		textureCache_.Clear();
		filterEffect_.Shutdown();
		stageRenderer_.Shutdown();
		backend_.Shutdown();
		renderingFailed_ = false;
	}

	void ModernRenderSystem::ApplyGraphicsSettings()
	{
		const unsigned int revision = Render::GraphicsSettingsRevision();
		if(revision == appliedSettingsRevision_)
			return;
		// Initialize's vsync and MSAA arguments hold until the settings change.
		const bool initializing = appliedSettingsRevision_ == ~0u;
		appliedSettingsRevision_ = revision;
		const auto &settings = Render::CurrentGraphicsSettings();
		if(!initializing)
		{
			backend_.SetVSync(settings.vsync);
			sceneSampleLimit_ = std::clamp(settings.MultisampleLimit(), 1u, 8u);
		}
		// The next frame re-evaluates the scene sample cap against the new limit.
		videoMemoryChecked_ = {};
		filterEffect_.SetPostAntiAliasing(settings.antiAliasing == Render::AntiAliasing::Fxaa ?
			PostAntiAliasing::Fxaa : settings.antiAliasing == Render::AntiAliasing::Smaa ?
			PostAntiAliasing::Smaa : PostAntiAliasing::Off);
		// Programs only: the camera depth, occlusion and history targets follow the
		// first scene that uses them. A disabled effect releases its resources,
		// so its Ready() keeps it out of every frame.
		if(settings.ambientOcclusion || settings.contactShadows)
		{
			if(!ambientOcclusion_.Ready())
				ambientOcclusion_.Initialize(backend_.Device());
		}
		else if(ambientOcclusion_.Ready())
		{
			ambientOcclusion_.Shutdown();
			stageRenderer_.SetSceneOcclusionTextures({}, {});
			currentAmbientOcclusion_ = resolvedAmbientOcclusion_ = resolvedContactShadows_ = false;
			resolvedIndirectLight_ = false;
		}
		if(settings.rayTracing)
		{
			if(!rayScene_.Ready() && rayScene_.Initialize(backend_.Device()))
				stageRenderer_.SetRayScene(&rayScene_);
		}
		else if(rayScene_.Ready())
		{
			stageRenderer_.SetRayScene(nullptr);
			rayScene_.Shutdown();
		}
		if(settings.TemporalAntialiasing())
		{
			if(!temporal_.Ready())
				temporal_.Initialize(backend_.Device());
		}
		else if(temporal_.Ready())
		{
			temporal_.Shutdown();
			temporalHistoryValid_ = false;
			stageRenderer_.SetScreenReflectionTextures({}, {});
		}
		if(settings.localProbes)
		{
			if(!localProbes_[0].Ready() && localProbes_[0].Initialize(backend_.Device(), true) &&
				!localProbes_[1].Initialize(backend_.Device(), true))
				localProbes_[0].Shutdown();
		}
		else if(localProbes_[0].Ready())
		{
			stageRenderer_.SetLocalProbe(nullptr);
			localProbes_[0].Shutdown();
			localProbes_[1].Shutdown();
			localResources_.Clear();
			localValid_ = localCapturing_ = localCaptureFrame_ = false;
			localCurrent_ = localFace_ = 0;
		}
		if(settings.cameraMotionBlur)
		{
			if(!motionBlur_.Ready())
				motionBlur_.Initialize(backend_.Device());
		}
		else if(motionBlur_.Ready())
			motionBlur_.Shutdown();
		if(settings.volumetric != Render::VolumetricQuality::Off)
		{
			if(!volumetric_.Ready())
				volumetric_.Initialize(backend_.Device());
		}
		else if(volumetric_.Ready())
			volumetric_.Shutdown();
		if(settings.depthOfField)
		{
			if(!depthOfField_.Ready())
				depthOfField_.Initialize(backend_.Device());
		}
		else if(depthOfField_.Ready())
			depthOfField_.Shutdown();
	}

	void ModernRenderSystem::UpdateSceneSampleCap(int width, int height)
	{
		const auto now = std::chrono::steady_clock::now();
		if(videoMemoryChecked_ != std::chrono::steady_clock::time_point{} &&
			now - videoMemoryChecked_ < std::chrono::milliseconds(500))
			return;
		videoMemoryChecked_ = now;
		videoMemory_ = backend_.QueryVideoMemory();
		const auto bytesPerSample = static_cast<std::uint64_t>(std::max(width, 0)) *
			static_cast<std::uint64_t>(std::max(height, 0)) * ModernFilterEffect::kSceneBytesPerSample;
		const unsigned int limit = std::max(1u, std::min<unsigned int>(filterEffect_.SampleLimit(), sceneSampleLimit_));
		const unsigned int cap = sampleGovernor_.Update(videoMemory_, bytesPerSample, limit,
			std::chrono::duration<double>(now - governorEpoch_).count());
		if(cap != sceneSampleCap_ && sceneSampleCap_ != 0)
			Log::getInstance()->output(LOG_DEBUG,
				"Scene MSAA cap %u -> %u (limit %u): video memory %llu of %llu MiB, headroom %lld MiB",
				sceneSampleCap_, cap, limit,
				static_cast<unsigned long long>(videoMemory_.usage >> 20),
				static_cast<unsigned long long>(videoMemory_.budget >> 20),
				static_cast<long long>(videoMemory_.headroom / (1 << 20)));
		sceneSampleCap_ = cap;
		filterEffect_.SetSampleCap(cap);
	}

	bool ModernRenderSystem::Resize(int width, int height)
	{
		if(renderingFailed_) return false;
		FlushWorld();
		if (!backend_.Resize(width, height)) return false;
		smSetViewportSize(width, height);
		return true;
	}

	bool ModernRenderSystem::BeginFrame(int width, int height, const float clearColor[4])
	{
		if(renderingFailed_) return false;
		ApplyGraphicsSettings();
		// Textures prepared on worker threads become resident before any capture, for a share of the frame's time.
		const auto frameStart = std::chrono::steady_clock::now();
		if(lastFrameStart_ != std::chrono::steady_clock::time_point{})
			frameInterval_ = SmoothFrameInterval(frameInterval_,
				std::chrono::duration_cast<std::chrono::microseconds>(frameStart - lastFrameStart_));
		lastFrameStart_ = frameStart;
		textureCache_.UploadPreparedTextures(backend_.Device(), FrameUploadBudget(frameInterval_));
		environmentLighting_ = {};
		pointShadowCandidates_.count = 0;
		volumetricLamps_.count = 0;
		volumetricLampSource_ = nullptr;
		surfaceClockSet_ = false;
		pointShadowViews_.clear();
		pointShadowViewsUnbounded_ = false;
		pointShadowUpdates_ = 0;
		pointShadowDraws_ = 0;
		pointShadowCpuMs_ = 0;
		pointShadowFrameActive_ = pendingPointShadows_ = currentPointShadows_ = false;
		stageShadowSubmissions_.clear();
		actorShadowSubmissions_.clear();
		shadowPaletteData_.clear();
		shadowFrameResources_.Clear();
		worldFrameResources_.Clear();
		environmentResources_.Clear();
		sceneCommands_.Clear();
		sceneCaptureActive_ = false;
		worldCompleted_ = false;
		currentWorldShadows_ = false;
		sceneReplayedCommands_ = 0;
		sceneReplaySegments_ = 0;
		sceneCapturedVertexBytes_ = 0;
		stageShadowCasters_ = 0;
		actorShadowCasters_ = 0;
		stageRenderer_.ResetStatistics();
		stageRenderer_.BeginFrame();
		rayScene_.EndFrame();
		uiRenderer_.ResetStatistics();
		projectedPrimitiveRenderer_.ResetStatistics();
		stageSubmissions_ = 0;
		actorSubmissions_ = 0;
		actorPrepareMs_ = actorCaptureMs_ = 0;
		statisticsFrameStart_ = std::chrono::steady_clock::now();
		if(!backend_.BeginFrame())
		{
			renderingFailed_ = true;
			return false;
		}
		frameWaitMs_ = backend_.FrameWaitMilliseconds();
		previousStageFields_.swap(frameStageFields_);
		frameStageFields_.clear();
		frameMetrics_.BeginFrame();
		++renderFrameIndex_;
		projectedPrimitiveRenderer_.BeginFrame(renderFrameIndex_);
		constexpr std::uint64_t kVisibilityLifetimeFrames = 300;
		for(auto it = visibilityFades_.begin(); it != visibilityFades_.end();)
		{
			if(it->second.lastUsedFrame + kVisibilityLifetimeFrames >= renderFrameIndex_)
				++it;
			else
				it = visibilityFades_.erase(it);
		}
		// A smaller scene needs the temporal resolve that reconstructs the output:
		// world views, judged by the previous frame.
		const unsigned int scale = temporal_.Ready() && temporalFrameActive_ ?
			std::clamp(Render::CurrentGraphicsSettings().renderScale, 50u, 100u) : 100u;
		const int renderWidth = std::max(1, static_cast<int>((static_cast<long long>(width) * scale + 50) / 100));
		const int renderHeight = std::max(1, static_cast<int>((static_cast<long long>(height) * scale + 50) / 100));
		UpdateSceneSampleCap(renderWidth, renderHeight);
		const bool ready = filterEffect_.BeginScene(backend_.Device(), backend_.Context(), renderWidth, renderHeight,
			clearColor);
		frameMetrics_.Conditions(width, height, filterEffect_.SampleCount());
		sceneCaptureActive_ = ready;
		renderingFailed_ = !ready;
		sceneWidth_ = renderWidth;
		sceneHeight_ = renderHeight;
		outputWidth_ = width;
		outputHeight_ = height;
		screenSpaceFrameActive_ = ready && (ambientOcclusion_.Ready() || temporal_.Ready() || motionBlur_.Ready() ||
			volumetric_.Ready() || depthOfField_.Ready()) && filterEffect_.SceneLinear();
		frameCameraValid_ = cameraDepthDone_ = cameraMotionValid_ = currentAmbientOcclusion_ = false;
		pendingAmbientOcclusion_ = frameIndirectReceivers_ = false;
		screenReflectionFrame_ = volumetricFrame_ = cameraDepthRendered_ = false;
		worldReplayed_ = worldLayerCaptured_ = false;
		shadowFocusSeen_ = false;
		localResources_.Clear();
		BeginLocalProbeFrame();
		worldViewRequested_ = temporalFrameResolved_ = temporalFrameActive_ = motionFrameActive_ = false;
		return ready;
	}

	bool ModernRenderSystem::EndFrame(int width, int height)
	{
		if(renderingFailed_) return false;
		FlushWorld();
		sceneCaptureActive_ = false;
		frameMetrics_.End(GpuProfilePass::World);
		const bool fallbackShadowUpdate = pendingShadowFrameValid_;
		// A world replayed before CompleteWorld still takes its motion, while the
		// casters remain: occlusion would come too late for its draws.
		UpdateCameraDepth(false);
		UpdatePointShadows();
		UpdateDirectionalShadows();
		frameMetrics_.Begin(GpuProfilePass::EnvironmentProbe);
		UpdateEnvironmentProbe();
		frameMetrics_.End(GpuProfilePass::EnvironmentProbe);
		frameMetrics_.Begin(GpuProfilePass::LocalProbe);
		UpdateLocalProbe();
		frameMetrics_.End(GpuProfilePass::LocalProbe);
		frameMetrics_.Begin(GpuProfilePass::Post);
		const auto now = std::chrono::steady_clock::now();
		filterEffect_.SetFrameSeconds(lastComposition_ == std::chrono::steady_clock::time_point{} ? 0.0f :
			std::chrono::duration<float>(now - lastComposition_).count());
		lastComposition_ = now;
		ModernTextureHandle overlays{};
		const auto temporalScene = ResolveTemporalEffects(overlays);
		// The view focus is set before its frame begins and serves that frame only.
		viewFocusValid_ = false;
		if(worldViewRequested_)
		{
			auto hdr = filterEffect_.HdrSettings();
			const auto &graphics = Render::CurrentGraphicsSettings();
			if(graphics.mesopicVision && viewLighting_.sceneExposure > 0.0f)
				hdr.mesopicLuminance = 1.0f / viewLighting_.sceneExposure;
			// Outdoors the view meters its own image against the light model and
			// takes the full Khronos PBR Neutral operator, toe included, as
			// Etervale's display transform does.
			hdr.autoExposure = viewLighting_.enabled && viewLighting_.exposure > 0.0f;
			hdr.neutralToe = hdr.neutralToe || hdr.autoExposure;
			hdr.incidentEv100 = viewLighting_.ev100;
			hdr.sceneExposure = viewLighting_.exposure;
			if(graphics.lensEffects)
				ApplyLensEffects(hdr, renderFrameIndex_);
			hdr.colorGrading = graphics.colorGrading;
			filterEffect_.SetHdrSettings(hdr);
		}
		filterEffect_.SetSharpening(temporalHistoryValid_ ? kTemporalSharpening : 0.0f);
		filterEffect_.Apply(backend_.Context(), backend_.BackBufferView(), width, height, temporalScene, overlays);
		if(compositionCaptureRequested_ && !compositionCaptureWithUi_)
		{
			compositionCaptureRequested_ = false;
			compositionCaptured_ = backend_.ReadPresentation(composition_, compositionWidth_, compositionHeight_);
		}
		filterEffect_.SetHdrSettings(HdrCompositionSettings{});
		// The UI draws LAST, onto the composited backbuffer, alpha-blended with depth
		// off — so the HUD sits on top of the 3D + post passes, before Present.
		frameMetrics_.End(GpuProfilePass::Post);
		frameMetrics_.Begin(GpuProfilePass::Ui);
		const std::size_t uiCommands = pendingUi_.commands.size();
		DrawPendingUi(width, height);
		frameMetrics_.End(GpuProfilePass::Ui);
		if(compositionCaptureRequested_)
		{
			compositionCaptureRequested_ = false;
			compositionCaptured_ = backend_.ReadPresentation(composition_, compositionWidth_, compositionHeight_);
		}

		if(Render::CurrentDeveloperSettings().renderStatistics)
		{
			const auto elapsed = std::chrono::steady_clock::now() - statisticsFrameStart_;
			const double renderMs = std::chrono::duration<double, std::milli>(elapsed).count();
			const DrawStatistics &stats = stageRenderer_.Statistics();
			statisticsTestedBatches_ += stats.testedBatches;
			statisticsRejectedBatches_ += stats.rejectedBatches;
			statisticsSubmittedDraws_ += stats.submittedDraws;
			statisticsSubmittedTriangles_ += stats.submittedTriangles;
			statisticsPointLightsTested_ += stats.pointLightsTested;
			statisticsPointLightsSelected_ += stats.pointLightsSelected;
			statisticsConstantBufferUpdates_ += stats.constantBufferUpdates;
			statisticsConstantBufferBytes_ += stats.constantBufferBytes;
			statisticsActorPaletteUpdates_ += stats.actorPaletteUpdates;
			statisticsActorPaletteBytes_ += stats.actorPaletteBytes;
			statisticsTextureBindings_ += stats.textureBindings;
			statisticsPipelineStateChanges_ += stats.pipelineStateChanges;
			statisticsShadowCascadesUpdated_ += stats.shadowCascadesUpdated;
			statisticsShadowDraws_ += stats.shadowDraws;
			statisticsShadowTriangles_ += stats.shadowTriangles;
			statisticsStageSubmissions_ += stageSubmissions_;
			statisticsActorSubmissions_ += actorSubmissions_;
			statisticsStageShadowCasters_ += stageShadowCasters_;
			statisticsActorShadowCasters_ += actorShadowCasters_;
			statisticsDepthVisibilityQueries_ += projectedPrimitiveRenderer_.IssuedVisibilityQueries();
			statisticsUiCommands_ += uiCommands;
			statisticsSceneCommands_ += sceneReplayedCommands_;
			statisticsSceneSegments_ += sceneReplaySegments_;
			statisticsSceneVertexBytes_ += sceneCapturedVertexBytes_;
			statisticsEarlyShadowFrames_ += currentWorldShadows_ ? 1 : 0;
			statisticsFallbackShadowFrames_ += fallbackShadowUpdate ? 1 : 0;
			statisticsRenderMs_ += renderMs;
			statisticsMaxRenderMs_ = std::max(statisticsMaxRenderMs_, renderMs);

			constexpr unsigned int kStatisticsWindow = 120;
			if(++statisticsFrames_ == kStatisticsWindow)
			{
				const double scale = 1.0 / static_cast<double>(statisticsFrames_);
				Log::getInstance()->output(LOG_DEBUG,
					"Render statistics (%u-frame average): cpuRenderMs=%.3f maxCpuRenderMs=%.3f stages=%.2f actors=%.2f worldDraws=%.2f testedBatches=%.2f rejectedBatches=%.2f submittedTris=%.2f pointLightsTested=%.2f pointLightsSelected=%.2f constantUpdates=%.2f constantKiB=%.2f paletteUpdates=%.2f paletteKiB=%.2f textureBindings=%.2f pipelineChanges=%.2f shadowCascades=%.2f shadowStageCasters=%.2f shadowActorCasters=%.2f shadowDraws=%.2f shadowTris=%.2f depthQueries=%.2f uiCommands=%.2f sceneCommands=%.2f sceneSegments=%.2f sceneVertexKiB=%.2f earlyShadowFrames=%llu fallbackShadowFrames=%llu textureBytes=%llu",
					statisticsFrames_, statisticsRenderMs_ * scale, statisticsMaxRenderMs_,
					statisticsStageSubmissions_ * scale, statisticsActorSubmissions_ * scale,
					statisticsSubmittedDraws_ * scale, statisticsTestedBatches_ * scale,
					statisticsRejectedBatches_ * scale, statisticsSubmittedTriangles_ * scale,
					statisticsPointLightsTested_ * scale, statisticsPointLightsSelected_ * scale,
					statisticsConstantBufferUpdates_ * scale,
					statisticsConstantBufferBytes_ * scale / 1024.0,
					statisticsActorPaletteUpdates_ * scale,
					statisticsActorPaletteBytes_ * scale / 1024.0,
					statisticsTextureBindings_ * scale,
					statisticsPipelineStateChanges_ * scale,
					statisticsShadowCascadesUpdated_ * scale,
					statisticsStageShadowCasters_ * scale,
					statisticsActorShadowCasters_ * scale,
					statisticsShadowDraws_ * scale,
					statisticsShadowTriangles_ * scale,
					statisticsDepthVisibilityQueries_ * scale,
					statisticsUiCommands_ * scale,
					statisticsSceneCommands_ * scale,
					statisticsSceneSegments_ * scale,
					statisticsSceneVertexBytes_ * scale / 1024.0,
					static_cast<unsigned long long>(statisticsEarlyShadowFrames_),
					static_cast<unsigned long long>(statisticsFallbackShadowFrames_),
					static_cast<unsigned long long>(textureCache_.ResidentBytes()));
				statisticsFrames_ = 0;
				statisticsTestedBatches_ = 0;
				statisticsRejectedBatches_ = 0;
				statisticsSubmittedDraws_ = 0;
				statisticsSubmittedTriangles_ = 0;
				statisticsPointLightsTested_ = 0;
				statisticsPointLightsSelected_ = 0;
				statisticsConstantBufferUpdates_ = 0;
				statisticsConstantBufferBytes_ = 0;
				statisticsActorPaletteUpdates_ = 0;
				statisticsActorPaletteBytes_ = 0;
				statisticsTextureBindings_ = 0;
				statisticsPipelineStateChanges_ = 0;
				statisticsShadowCascadesUpdated_ = 0;
				statisticsStageShadowCasters_ = 0;
				statisticsActorShadowCasters_ = 0;
				statisticsShadowDraws_ = 0;
				statisticsShadowTriangles_ = 0;
				statisticsStageSubmissions_ = 0;
				statisticsActorSubmissions_ = 0;
				statisticsDepthVisibilityQueries_ = 0;
				statisticsUiCommands_ = 0;
				statisticsSceneCommands_ = 0;
				statisticsSceneSegments_ = 0;
				statisticsSceneVertexBytes_ = 0;
				statisticsEarlyShadowFrames_ = 0;
				statisticsFallbackShadowFrames_ = 0;
				statisticsRenderMs_ = 0.0;
				statisticsMaxRenderMs_ = 0.0;
			}
		}
		Profiling::CpuFrameSample measuredCounters;
		if(frameMetrics_.Enabled())
		{
			const auto& measuredStats = stageRenderer_.Statistics();
			measuredCounters.actors = static_cast<std::uint32_t>(actorSubmissions_);
			measuredCounters.draws = static_cast<std::uint32_t>(measuredStats.submittedDraws);
			measuredCounters.triangles = measuredStats.submittedTriangles;
			measuredCounters.constantBytes = measuredStats.constantBufferBytes;
			measuredCounters.textureBytes = textureCache_.ResidentBytes();
			measuredCounters.uiDraws = uiRenderer_.Statistics().draws;
			measuredCounters.projectedDraws = projectedPrimitiveRenderer_.Statistics().draws;
			measuredCounters.uiVertexBytes = uiRenderer_.Statistics().vertexBytes;
			measuredCounters.projectedVertexBytes = projectedPrimitiveRenderer_.Statistics().vertexBytes;
			measuredCounters.shadowDraws = measuredStats.shadowDraws;
			measuredCounters.paletteBytes = measuredStats.actorPaletteBytes;
			measuredCounters.textureBindings = measuredStats.textureBindings;
			measuredCounters.pipelineStateChanges = measuredStats.pipelineStateChanges;
			measuredCounters.replaySegments = sceneReplaySegments_;
			measuredCounters.capturedVertexBytes = sceneCapturedVertexBytes_;
			measuredCounters.uiTextureBytes = uiTextureCache_.ResidentBytes();
			measuredCounters.actorPrepareMs = actorPrepareMs_;
			measuredCounters.actorCaptureMs = actorCaptureMs_;
			measuredCounters.testedBatches = measuredStats.testedBatches;
			measuredCounters.rejectedBatches = measuredStats.rejectedBatches;
			measuredCounters.pointLightsTested = measuredStats.pointLightsTested;
			measuredCounters.pointLightsSelected = measuredStats.pointLightsSelected;
		}
		frameMetrics_.BeforePresent();
		const auto submitEnd = std::chrono::steady_clock::now();
		const bool presented = backend_.EndFrame();
		renderingFailed_ = !presented;
		const auto presentEnd = std::chrono::steady_clock::now();
		RenderDiagnostics completed;
		completed.valid = presented;
		completed.cpuWaitMs = frameWaitMs_;
		completed.cpuSubmitMs = std::max(0.0,
			std::chrono::duration<double, std::milli>(submitEnd - statisticsFrameStart_).count() - frameWaitMs_);
		completed.presentMs = std::chrono::duration<double, std::milli>(presentEnd - submitEnd).count();
		if(diagnosticsPresentEnd_ != std::chrono::steady_clock::time_point{})
			completed.frameMs = std::chrono::duration<double, std::milli>(presentEnd - diagnosticsPresentEnd_).count();
		diagnosticsPresentEnd_ = presentEnd;
		const auto &completedStats = stageRenderer_.Statistics();
		completed.worldDraws = completedStats.submittedDraws;
		completed.shadowDraws = completedStats.shadowDraws;
		completed.depthPrepassDraws = completedStats.depthPrepassDraws;
		completed.triangles = completedStats.submittedTriangles;
		completed.testedBatches = completedStats.testedBatches;
		completed.rejectedBatches = completedStats.rejectedBatches;
		completed.constantUpdates = completedStats.constantBufferUpdates;
		completed.constantBytes = completedStats.constantBufferBytes;
		completed.paletteBytes = completedStats.actorPaletteBytes;
		completed.actorTimingsValid = frameMetrics_.Enabled();
		completed.actorPrepareMs = actorPrepareMs_;
		completed.actorCaptureMs = actorCaptureMs_;
		completed.actorSubmissions = actorSubmissions_;
		completed.skinnedDraws = completedStats.skinnedDraws;
		completed.skinnedShadowTested = completedStats.skinnedShadowTested;
		completed.skinnedShadowRejected = completedStats.skinnedShadowRejected;
		completed.pointShadowCandidates = pointShadowCandidates_.count;
		completed.pointShadowUpdates = pointShadowUpdates_;
		completed.pointShadowDraws = pointShadowDraws_;
		completed.pointShadowCpuMs = pointShadowCpuMs_;
		for(const auto& slot : pointShadowCache_.Slots())
			if(slot.occupied && slot.valid && slot.strength > 0)
				++completed.pointShadowResidents;
		measuredCounters.pointShadowCandidates = completed.pointShadowCandidates;
		measuredCounters.pointShadowResidents = completed.pointShadowResidents;
		measuredCounters.pointShadowUpdates = completed.pointShadowUpdates;
		measuredCounters.pointShadowDraws = completed.pointShadowDraws;
		measuredCounters.pointShadowCpuMs = completed.pointShadowCpuMs;
		measuredCounters.waitMs = frameWaitMs_;
		if(const auto* device = backend_.Device())
		{
			const std::uint64_t barriers = device->ImageBarriers();
			completed.imageBarriers = barriers - imageBarriersBefore_;
			measuredCounters.imageBarriers = completed.imageBarriers;
			imageBarriersBefore_ = barriers;
		}
		completed.textureBytes = textureCache_.ResidentBytes();
		completed.width = width;
		completed.height = height;
		completed.swapInterval = backend_.SwapInterval();
		completed.gpu = frameMetrics_.GpuTimings();
		completed.sampleCount = filterEffect_.SampleCount();
		completed.sampleLimit = sceneSampleLimit_;
		completed.videoMemoryValid = videoMemory_.valid;
		completed.videoMemoryUsage = videoMemory_.usage;
		completed.videoMemoryBudget = videoMemory_.budget;
		diagnostics_.Record(completed);
		frameMetrics_.AfterPresent(statisticsFrameStart_, measuredCounters, presented);
		return presented;
	}

	void ModernRenderSystem::ConfigurePostEffects(bool motionBlur, unsigned int motionAlpha,
			bool brightContrast, unsigned int brightContrastAlpha)
	{
		FilterEffectSettings settings = filterEffect_.Settings();
		settings.motionBlur = motionBlur;
		settings.brightContrast = brightContrast;
		settings.motionAlpha = (float)std::min(motionAlpha, 255u) / 255.0f;
		settings.brightContrastAlpha = (float)std::min(brightContrastAlpha, 255u) / 255.0f;
		filterEffect_.SetSettings(settings);
	}
}
}
