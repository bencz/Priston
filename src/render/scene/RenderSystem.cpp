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
	bool ModernRenderSystem::Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync)
	{
		if(!backend_.Initialize(window, width, height, vsync))
			return false;
		smSetViewportSize(width, height);
		if(!stageRenderer_.Initialize(backend_.Device()) ||
		   !filterEffect_.Initialize(backend_.Device()) ||
		   !projectedPrimitiveRenderer_.Initialize(backend_.Device()))
		{
			Shutdown();
			return false;
		}
		// Shadow allocation is an optional quality capability. A driver that
		// cannot create the depth targets still runs the complete base renderer.
		if(!shadowMap_.Initialize(backend_.Device(), kDirectionalShadowResolution))
			shadowMap_.Initialize(backend_.Device(), kDirectionalShadowFallbackResolution);
		if(shadowMap_.Ready())
			stageRenderer_.SetShadowTextures(shadowMap_.DepthResources());
		if(pointShadowMap_.Initialize(backend_.Device(), kPointShadowResolution, true))
			stageRenderer_.SetPointShadowTexture(pointShadowMap_.DepthResources()[0]);
		if(!uiRenderer_.Initialize(backend_.Device()))
		{
			Shutdown();
			return false;
		}
		frameMetrics_.Initialize(backend_);
		return true;
	}

	void ModernRenderSystem::Shutdown()
	{
		diagnostics_ = {};
		diagnosticsPresentEnd_ = {};
		frameMetrics_.Shutdown();
		stageRenderer_.SetShadowTextures(nullptr);
		stageRenderer_.SetPointShadowTexture(0);
		pointShadowMap_.Shutdown();
		pointShadowCandidates_.count = 0;
		pointShadowCache_ = {};
		pointShadowUpdateTime_ = {};
		pointShadowFrameActive_ = pendingPointShadows_ = currentPointShadows_ = false;
		shadowMap_.Shutdown();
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
		pendingUi_.Clear();
		textureCache_.Clear();
		filterEffect_.Shutdown();
		stageRenderer_.Shutdown();
		backend_.Shutdown();
	}

	bool ModernRenderSystem::Resize(int width, int height)
	{
		FlushWorld();
		if (!backend_.Resize(width, height)) return false;
		smSetViewportSize(width, height);
		return true;
	}

	bool ModernRenderSystem::BeginFrame(int width, int height, const float clearColor[4])
	{
		environmentLighting_ = {};
		pointShadowCandidates_.count = 0;
		pointShadowFrameActive_ = pendingPointShadows_ = currentPointShadows_ = false;
		stageShadowSubmissions_.clear();
		actorShadowSubmissions_.clear();
		shadowPaletteData_.clear();
		shadowFrameResources_.Clear();
		worldFrameResources_.Clear();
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
		stageSubmissions_ = 0;
		actorSubmissions_ = 0;
		actorPrepareMs_ = actorCaptureMs_ = 0;
		statisticsFrameStart_ = std::chrono::steady_clock::now();
		if(!backend_.BeginFrame())
			return false;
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
		const bool ready = filterEffect_.BeginScene(backend_.Device(), backend_.Context(), width, height, clearColor);
		frameMetrics_.Conditions(width, height, filterEffect_.SampleCount());
		sceneCaptureActive_ = ready;
		return ready;
	}

	void ModernRenderSystem::EndFrame(int width, int height)
	{
		FlushWorld();
		sceneCaptureActive_ = false;
		frameMetrics_.End(GpuProfilePass::World);
		const bool fallbackShadowUpdate = pendingShadowFrameValid_;
		UpdatePointShadows();
		UpdateDirectionalShadows();
		frameMetrics_.Begin(GpuProfilePass::Post);
		filterEffect_.Apply(backend_.Context(), backend_.BackBufferView(), width, height);
		// The UI draws LAST, onto the composited backbuffer, alpha-blended with depth
		// off — so the HUD sits on top of the 3D + post passes, before Present.
		frameMetrics_.End(GpuProfilePass::Post);
		frameMetrics_.Begin(GpuProfilePass::Ui);
		const std::size_t uiCommands = pendingUi_.commands.size();
		DrawPendingUi(width, height);
		frameMetrics_.End(GpuProfilePass::Ui);

		static const bool reportStatistics = std::getenv("PRISTON_RENDER_STATS") != nullptr;
		if(reportStatistics)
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
		}
		frameMetrics_.BeforePresent();
		const auto submitEnd = std::chrono::steady_clock::now();
		backend_.EndFrame();
		const auto presentEnd = std::chrono::steady_clock::now();
		RenderDiagnostics completed;
		completed.valid = true;
		completed.cpuSubmitMs = std::chrono::duration<double, std::milli>(submitEnd - statisticsFrameStart_).count();
		completed.presentMs = std::chrono::duration<double, std::milli>(presentEnd - submitEnd).count();
		if(diagnosticsPresentEnd_ != std::chrono::steady_clock::time_point{})
			completed.frameMs = std::chrono::duration<double, std::milli>(presentEnd - diagnosticsPresentEnd_).count();
		diagnosticsPresentEnd_ = presentEnd;
		const auto &completedStats = stageRenderer_.Statistics();
		completed.worldDraws = completedStats.submittedDraws;
		completed.shadowDraws = completedStats.shadowDraws;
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
		completed.textureBytes = textureCache_.ResidentBytes();
		completed.width = width;
		completed.height = height;
		completed.swapInterval = backend_.SwapInterval();
		completed.gpu = frameMetrics_.GpuTimings();
		completed.sampleCount = filterEffect_.SampleCount();
		diagnostics_.Record(completed);
		frameMetrics_.AfterPresent(statisticsFrameStart_, measuredCounters);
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
