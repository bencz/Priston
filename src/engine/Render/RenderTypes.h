#include <cstdlib>
#include "Log/Log.h"
#pragma once

#include <chrono>
#include <cmath>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <utility>

#include "Render/RenderMath.h"
#include "Render/UiDrawList.h"
#include "Render/profiling/RenderFrameMetrics.h"

#if defined(PRISTON_RENDER_OPENGL)

#include "Render/opengl/OpenGLActorResources.h"
#include "Render/opengl/OpenGLFilterEffect.h"
#include "Render/opengl/OpenGLRenderBackend.h"
#include "Render/opengl/OpenGLShadowMap.h"
#include "Render/opengl/OpenGLProjectedPrimitiveRenderer.h"
#include "Render/opengl/OpenGLStageRenderer.h"
#include "Render/opengl/OpenGLStageResources.h"
#include "Render/opengl/OpenGLTextureCache.h"
#include "Render/opengl/OpenGLUiRenderer.h"
#include "Render/opengl/OpenGLUiTextureCache.h"

namespace Priston
{
namespace Render
{
	typedef OpenGLRenderBackend ModernRenderBackend;
	typedef OpenGLFilterEffect ModernFilterEffect;
	typedef OpenGLStageRenderer ModernStageRenderer;
	typedef OpenGLTextureCache ModernTextureCache;
	typedef OpenGLStageResources ModernStageResources;
	typedef OpenGLActorResources ModernActorResources;
	typedef OpenGLUiRenderer ModernUiRenderer;
	typedef OpenGLUiTextureCache ModernUiTextureCache;
	typedef OpenGLProjectedPrimitiveRenderer ModernProjectedPrimitiveRenderer;
	typedef OpenGLShadowMap ModernShadowMap;
}
}

#elif defined(PRISTON_RENDER_D3D11)

#include "Render/d3d/D3D11ActorResources.h"
#include "Render/d3d/D3D11FilterEffect.h"
#include "Render/d3d/D3D11RenderBackend.h"
#include "Render/d3d/D3D11ShadowMap.h"
#include "Render/d3d/D3D11ProjectedPrimitiveRenderer.h"
#include "Render/d3d/D3D11StageRenderer.h"
#include "Render/d3d/D3D11StageResources.h"
#include "Render/d3d/D3D11TextureCache.h"
#include "Render/d3d/D3D11UiRenderer.h"
#include "Render/d3d/D3D11UiTextureCache.h"

namespace Priston
{
namespace Render
{
	typedef D3D11RenderBackend ModernRenderBackend;
	typedef D3D11FilterEffect ModernFilterEffect;
	typedef D3D11StageRenderer ModernStageRenderer;
	typedef D3D11TextureCache ModernTextureCache;
	typedef D3D11StageResources ModernStageResources;
	typedef D3D11ActorResources ModernActorResources;
	typedef D3D11UiRenderer ModernUiRenderer;
	typedef D3D11UiTextureCache ModernUiTextureCache;
	typedef D3D11ProjectedPrimitiveRenderer ModernProjectedPrimitiveRenderer;
	typedef D3D11ShadowMap ModernShadowMap;
	}
	}

#else

#error "Select PRISTON_RENDER_OPENGL or PRISTON_RENDER_D3D11 through CMake."

#endif

namespace Priston
{
namespace Render
{
	class ModernRenderSystem
	{
	public:
		bool Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync)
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
#if defined(PRISTON_RENDER_OPENGL)
			if(!shadowMap_.Initialize(kDirectionalShadowResolution))
				shadowMap_.Initialize(kDirectionalShadowFallbackResolution);
			if(shadowMap_.Ready())
				stageRenderer_.SetShadowTextures(shadowMap_.DepthTextures());
#else
			if(!shadowMap_.Initialize(backend_.Device(), kDirectionalShadowResolution))
				shadowMap_.Initialize(backend_.Device(), kDirectionalShadowFallbackResolution);
			if(shadowMap_.Ready())
				stageRenderer_.SetShadowTextures(shadowMap_.DepthViews());
#endif
			if(!uiRenderer_.Initialize(backend_.Device()))
			{
				Shutdown();
				return false;
			}
			frameMetrics_.Initialize(backend_, vsync);
			return true;
		}

		void Shutdown()
		{
			frameMetrics_.Shutdown();
			stageRenderer_.SetShadowTextures(nullptr);
			shadowMap_.Shutdown();
			stageShadowSubmissions_.clear();
			actorShadowSubmissions_.clear();
			shadowPaletteData_.clear();
			shadowFrameActive_ = false;
			pendingShadowFrameValid_ = false;
			shadowSnapOriginValid_ = false;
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

		bool Resize(int width, int height)
		{
			if (!backend_.Resize(width, height)) return false;
			smSetViewportSize(width, height);
			return true;
		}

		const DrawStatistics &Statistics() const
		{
			return stageRenderer_.Statistics();
		}
		size_t ResidentTextureBytes() const
		{
			return textureCache_.ResidentBytes();
		}

		bool BeginFrame(int width, int height, const float clearColor[4])
		{
			stageShadowSubmissions_.clear();
			actorShadowSubmissions_.clear();
			shadowPaletteData_.clear();
			stageShadowCasters_ = 0;
			actorShadowCasters_ = 0;
			stageRenderer_.ResetStatistics();
			stageSubmissions_ = 0;
			actorSubmissions_ = 0;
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
#if defined(PRISTON_RENDER_OPENGL)
			frameMetrics_.Conditions(width, height, backend_.SampleCount());
#else
			frameMetrics_.Conditions(width, height, filterEffect_.SampleCount());
#endif
			return ready;
		}

		void DrawMesh(const ModernStageResources &resource, const StageShaderConstants &constants,
			const FramePointLights &frameLights, DWORD renderTime, bool depthWriteEnabled)
		{
			++stageSubmissions_;
			StageShaderConstants drawConstants = constants;
			PopulateDirectionalShadowConstants(&drawConstants);
			stageRenderer_.Draw(backend_.Context(), resource.Mesh(), drawConstants, frameLights, renderTime,
				depthWriteEnabled, &resource.BatchTextures());
			if(shadowFrameActive_ && depthWriteEnabled)
			{
				stageShadowSubmissions_.push_back({&resource, renderTime, constants.alphaRef});
				++stageShadowCasters_;
			}
		}

		void DrawMesh(const ModernActorResources &resource, const StageShaderConstants &constants,
			const FramePointLights &frameLights, const float worldAnchor[3],
			DWORD renderTime, bool depthWriteEnabled, bool backdrop = false)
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

		void SetDirectionalShadowFrame(const DirectionalShadowFrame *frame)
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

		void CaptureActorShadow(const ModernActorResources &resource,
			const float worldAnchor[3], DWORD renderTime, float alphaRef)
		{
			if(shadowFrameActive_)
				CaptureActorShadowSubmission(resource, worldAnchor, renderTime, alphaRef);
		}

		bool DirectionalShadowsReady() const
		{
			if(!shadowFrameActive_ || !shadowMap_.Ready())
				return false;
			for(bool valid : shadowCascadeValid_)
				if(!valid)
					return false;
			return true;
		}

		bool DirectionalShadowsActive() const
		{
			// This is the frame's presentation policy, independent of whether every
			// cascade has completed its first update. The legacy character decal must
			// never be mixed with the directional system: doing so leaves the fixed
			// bshadow.bmp circle below actors and can also double-darken the CSM result.
			return shadowFrameActive_;
		}

		bool UploadStageResources(ModernStageResources &resource, const StageMesh &mesh)
		{
			return resource.Upload(backend_.Device(), backend_.Context(), mesh, &textureCache_);
		}

		bool UpdateDeformedResources(ModernActorResources &resource, const ActorFrameMesh &mesh, DWORD renderTime)
		{
			return resource.UpdateDeformed(backend_.Device(), backend_.Context(), mesh, renderTime, &textureCache_);
		}

		bool UpdateStageTextures(ModernStageResources &resource, DWORD renderTime, bool loadAllPending = false)
		{
			return resource.UpdateTextures(backend_.Device(), backend_.Context(), &textureCache_, renderTime, loadAllPending);
		}

		bool UpdateActorResources(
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

		bool UpdateStageObjectResources(ModernActorResources &resource,
			smSTAGE_OBJ3D &stageObject, const POINT3D &lightDirection,
			float renderScale, DWORD renderTime)
		{
			resource.SetRenderScale(renderScale);
			return resource.UpdateStageObject(backend_.Device(), backend_.Context(),
				stageObject, lightDirection, renderTime, &textureCache_);
		}

		void EndFrame(int width, int height)
		{
			frameMetrics_.End(GpuProfilePass::World);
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
				statisticsRenderMs_ += renderMs;
				statisticsMaxRenderMs_ = std::max(statisticsMaxRenderMs_, renderMs);

				constexpr unsigned int kStatisticsWindow = 120;
				if(++statisticsFrames_ == kStatisticsWindow)
				{
					const double scale = 1.0 / static_cast<double>(statisticsFrames_);
					Log::getInstance()->output(LOG_DEBUG,
						"Render statistics (%u-frame average): cpuRenderMs=%.3f maxCpuRenderMs=%.3f stages=%.2f actors=%.2f worldDraws=%.2f testedBatches=%.2f rejectedBatches=%.2f submittedTris=%.2f pointLightsTested=%.2f pointLightsSelected=%.2f constantUpdates=%.2f constantKiB=%.2f paletteUpdates=%.2f paletteKiB=%.2f textureBindings=%.2f pipelineChanges=%.2f shadowCascades=%.2f shadowStageCasters=%.2f shadowActorCasters=%.2f shadowDraws=%.2f shadowTris=%.2f depthQueries=%.2f uiCommands=%.2f textureBytes=%llu",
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
			backend_.EndFrame();
			frameMetrics_.AfterPresent(statisticsFrameStart_, measuredCounters);
		}

		// Clears ONLY the depth buffer (passthrough to the backend). Used to draw a
		// pass on top of everything already rendered this frame (e.g. a focused
		// portrait that must not be occluded by the stage).
		void ClearDepth() { filterEffect_.ClearDepth(backend_.Context()); }
		bool ClearScene(int width, int height, const float clearColor[4])
		{
			return filterEffect_.BeginScene(
				backend_.Device(), backend_.Context(), width, height, clearColor);
		}
		void SetScissorRect(bool enabled, int left, int top, int right, int bottom)
		{
			backend_.SetScissorRect(enabled, left, top, right, bottom);
		}

		// Registers a UI texture by path (cached); returns a stable id or -1.
		int LoadUiTexture(const char *path)
		{
			const UiTexture *tex = uiTextureCache_.Load(backend_.Device(), path);
			if(!tex)
				return -1;
			const auto existing = uiTextureIds_.find(tex);
			if (existing != uiTextureIds_.end())
			{
				return existing->second;
			}
			const int id = static_cast<int>(uiTextures_.size());
			uiTextures_.push_back(tex);
			uiTextureIds_.emplace(tex, id);
			return id;
		}
		int LoadUiTextureWithOpacity(const char *path, const char *opacityPath)
		{
			const UiTexture *tex = uiTextureCache_.LoadWithOpacity(backend_.Device(), path, opacityPath);
			if(!tex)
				return -1;
			const auto existing = uiTextureIds_.find(tex);
			if(existing != uiTextureIds_.end())
				return existing->second;
			const int id = static_cast<int>(uiTextures_.size());
			uiTextures_.push_back(tex);
			uiTextureIds_.emplace(tex, id);
			return id;
		}
		// Registers a UI texture from raw RGBA (the decoded font atlas); returns its id.
		int CreateUiTexture(const char *key, const unsigned char *rgba, int width, int height)
		{
			const UiTexture *tex = uiTextureCache_.CreateFromRgba(backend_.Device(), key, rgba, width, height);
			if(!tex)
				return -1;
			const auto existing = uiTextureIds_.find(tex);
			if (existing != uiTextureIds_.end())
			{
				return existing->second;
			}
			const int id = static_cast<int>(uiTextures_.size());
			uiTextures_.push_back(tex);
			uiTextureIds_.emplace(tex, id);
			return id;
		}
		bool UpdateUiTexture(int id, const unsigned char *rgba, int width, int height)
		{
			if(id < 0 || id >= (int)uiTextures_.size() || !uiTextures_[id])
				return false;
			return uiTextureCache_.UpdateFromRgba(
				backend_.Device(), const_cast<UiTexture *>(uiTextures_[id]), rgba, width, height);
		}
		bool UiTextureSize(int id, int *width, int *height) const
		{
			if(id < 0 || id >= (int)uiTextures_.size() || !uiTextures_[id])
				return false;
			if(width)
				*width = uiTextures_[id]->width;
			if(height)
				*height = uiTextures_[id]->height;
			return true;
		}
		// Callers may submit independent legacy and retained-mode UI lists. Copying the
		// commands keeps their lifetime independent and preserves submission order.
		void SubmitUi(const UiDrawList *list)
		{
			if(!list || list->commands.empty())
				return;
			pendingUi_.commands.insert(pendingUi_.commands.end(), list->commands.begin(), list->commands.end());
		}

		// Preserve legacy draw ordering when an immediate 3D pass is inserted
		// between two UI passes, as happens for character and NPC portraits.
		void FlushUi(int width, int height)
		{
			DrawPendingUi(width, height);
		}

		// D3D7 XYZRHW geometry belongs to the active scene whenever depth testing is
		// enabled. Drawing it here retains the scene depth buffer; deferring it with
		// the HUD would composite particles after post-processing and discard z.
		void DrawScreenTriangles(int textureId, const UiSpriteVertex* vertices, std::size_t count,
			UiBlendMode blendMode, UiDepthMode depthMode, UiSamplingMode samplingMode,
			UiAddressMode addressU, UiAddressMode addressV,
			float alphaRef, int width, int height)
		{
			if(!vertices || count == 0 || count % 3 != 0 || width <= 0 || height <= 0)
				return;
			const UiTexture* texture = textureId >= 0 && textureId < static_cast<int>(uiTextures_.size())
				? uiTextures_[textureId] : nullptr;
			uiRenderer_.Begin(backend_.Context(), width, height);
			uiRenderer_.SetBlendMode(blendMode);
			uiRenderer_.SetDepthMode(depthMode);
			uiRenderer_.SetSamplingMode(samplingMode);
			uiRenderer_.SetAddressMode(addressU, addressV);
			uiRenderer_.SetAlphaRef(alphaRef);
			uiRenderer_.DrawTriangles(vertices, count, texture);
			uiRenderer_.End(backend_.Context());
		}

		void DrawProjectedTriangles(const ProjectedPrimitiveVertex *vertices, std::size_t count,
			const int textureIds[kMaxMaterialTextureStages], const ProjectedPrimitiveState &state,
			UiBlendMode blendMode, UiDepthMode depthMode, float alphaRef, int width, int height)
		{
			if(!vertices || count == 0 || count % 3 != 0 || width <= 0 || height <= 0)
				return;
			const UiTexture *textures[kMaxMaterialTextureStages] = {};
			for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			{
				const int id = textureIds ? textureIds[stage] : -1;
				if(id >= 0 && id < static_cast<int>(uiTextures_.size()))
					textures[stage] = uiTextures_[id];
			}
			projectedPrimitiveRenderer_.Draw(backend_.Context(), vertices, count, textures,
				state, blendMode, depthMode, alphaRef, width, height);
		}

		// Tests a small screen-space area at the source depth and returns a temporally
		// filtered visibility. The GPU result is consumed on a later frame, avoiding
		// the pipeline stall caused by reading the scene depth buffer synchronously.
		float TestDepthVisibility(std::uint64_t key, float centerX, float centerY,
			float depth, int width, int height)
		{
			if(width <= 0 || height <= 0)
				return 1.0f;
			constexpr float kProbeRadius = 4.0f;
			const float left = centerX - kProbeRadius;
			const float right = centerX + kProbeRadius;
			const float top = centerY - kProbeRadius;
			const float bottom = centerY + kProbeRadius;
			const float z = std::clamp(depth, 0.0f, 1.0f);
			ProjectedPrimitiveVertex probe[6] = {};
			const float positions[6][2] = {
				{left, top}, {right, top}, {left, bottom},
				{right, top}, {right, bottom}, {left, bottom}};
			for(unsigned int index = 0; index < 6; ++index)
			{
				probe[index].position[0] = positions[index][0];
				probe[index].position[1] = positions[index][1];
				probe[index].position[2] = z;
				probe[index].diffuse = 0xffffffffu;
				probe[index].rhw = 1.0f;
			}

			const float probePixelArea = (right - left) * (bottom - top);
#if defined(PRISTON_RENDER_OPENGL)
			const float expectedSamples = probePixelArea *
				static_cast<float>(backend_.SampleCount());
#else
			const float expectedSamples = probePixelArea *
				static_cast<float>(filterEffect_.SampleCount());
#endif
			const float coverage = projectedPrimitiveRenderer_.TestDepthVisibility(
				backend_.Context(), key, probe, 6, width, height,
				expectedSamples);
			const auto now = std::chrono::steady_clock::now();
			auto inserted = visibilityFades_.emplace(key, VisibilityFade{});
			VisibilityFade &fade = inserted.first->second;
			if(inserted.second)
				fade.lastUpdate = now;
			const float elapsed = std::clamp(
				std::chrono::duration<float>(now - fade.lastUpdate).count(), 0.0f, 0.1f);
			const float target = std::clamp(coverage, 0.0f, 1.0f);
			const float response = target > fade.opacity ? 10.0f : 7.0f;
			const float blend = 1.0f - std::exp(-response * elapsed);
			fade.opacity += (target - fade.opacity) * blend;
			fade.lastUpdate = now;
			fade.lastUsedFrame = renderFrameIndex_;
			return std::clamp(fade.opacity, 0.0f, 1.0f);
		}

		bool PreloadTexture(const smTEXTUREHANDLE *texture, const void *owner = nullptr)
		{
#if defined(PRISTON_RENDER_OPENGL)
			return textureCache_.Load(backend_.Device(), backend_.Context(), texture, false, owner) != 0;
#else
			return textureCache_.Load(backend_.Device(), backend_.Context(), texture, owner) != 0;
#endif
		}

		void ReloadTextures() { textureCache_.Clear(); }

		void ConfigurePostEffects(bool motionBlur, unsigned int motionAlpha,
			bool brightContrast, unsigned int brightContrastAlpha)
		{
			FilterEffectSettings settings = filterEffect_.Settings();
			settings.motionBlur = motionBlur;
			settings.brightContrast = brightContrast;
			settings.motionAlpha = (float)std::min(motionAlpha, 255u) / 255.0f;
			settings.brightContrastAlpha = (float)std::min(brightContrastAlpha, 255u) / 255.0f;
			filterEffect_.SetSettings(settings);
		}

		private:
		// The high profile uses 3072 texels per cascade. This raises linear shadow
		// detail by 50% while the 2048 fallback keeps older GPUs operational.
		static constexpr int kDirectionalShadowResolution = 3072;
		static constexpr int kDirectionalShadowFallbackResolution = 2048;
		// Receiver coverage follows the values validated by TestEngine against the
		// complete game maps. Each texture has a guard band so tall/off-centre
		// geometry continues casting while receivers cross cascade boundaries.
		inline static constexpr float kShadowReceiverRadius[kDirectionalShadowCascadeCount] = {
			350.0f, 1250.0f, 5200.0f};
		inline static constexpr float kShadowCaptureRadius[kDirectionalShadowCascadeCount] = {
			384.0f, 1344.0f, 5376.0f};
		inline static constexpr float kShadowCascadeDepth[kDirectionalShadowCascadeCount] = {
			1800.0f, 3200.0f, 7000.0f};
		struct StageShadowSubmission
		{
			const ModernStageResources *resource = nullptr;
			DWORD renderTime = 0;
			float alphaRef = 0.0f;
		};
		struct ActorShadowSubmission
		{
			const ModernActorResources *resource = nullptr;
			float worldAnchor[3] = {};
			DWORD renderTime = 0;
			float alphaRef = 0.0f;
			// Offsets address one frame-owned flat palette arena. This retains each
			// actor transform without a heap allocation per visible MMO entity.
			std::size_t paletteOffset = 0;
			std::size_t paletteCount = 0;
		};

		bool ActorPassCastsDirectionalShadow(const StageShaderConstants &constants) const
		{
			// smRender uses negative Color_A for vanish, after-images, projected
			// shadows and other translucent duplicates. Solid players/NPCs stay at
			// zero (or a positive flash adjustment) and must cast regardless of the
			// compatibility color pass's current depth-write flag.
			return shadowFrameActive_ && constants.colorAdjustment[3] >= -0.5f;
		}

		void PopulateDirectionalShadowConstants(StageShaderConstants *constants,
			bool receiveShadow = true) const
		{
			if(!constants)
				return;
			std::fill(&constants->lightViewProjection[0][0],
				&constants->lightViewProjection[0][0] +
				kDirectionalShadowCascadeCount * 16, 0.0f);
			std::fill(constants->shadowParameters, constants->shadowParameters + 4, 0.0f);
			std::fill(constants->shadowCascadeCoverage,
				constants->shadowCascadeCoverage + 4, 0.0f);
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

		void CaptureActorShadowSubmission(const ModernActorResources &resource,
			const float worldAnchor[3], DWORD renderTime, float alphaRef)
		{
			ActorShadowSubmission submission;
			submission.resource = &resource;
			submission.renderTime = renderTime;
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

		bool ActorInsideShadowCascade(const ActorShadowSubmission &submission,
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

		void UpdateDirectionalShadows()
		{
			if(!pendingShadowFrameValid_ || !shadowMap_.Ready())
			{
				stageShadowSubmissions_.clear();
				actorShadowSubmissions_.clear();
				shadowPaletteData_.clear();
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
					if(submission.resource)
					{
						StageShaderConstants submissionConstants = shadowConstants;
						submissionConstants.alphaRef = submission.alphaRef;
#if defined(PRISTON_RENDER_OPENGL)
						stageRenderer_.DrawShadow(submission.resource->Mesh(), submissionConstants,
							submission.renderTime, &submission.resource->BatchTextures());
#else
						stageRenderer_.DrawShadow(backend_.Context(), submission.resource->Mesh(),
							submissionConstants, submission.renderTime,
							&submission.resource->BatchTextures());
#endif
					}
				}
				for(const ActorShadowSubmission &submission : actorShadowSubmissions_)
				{
					if(!submission.resource ||
						!ActorInsideShadowCascade(submission, kShadowCaptureRadius[cascade]))
						continue;
					const ModernActorResources &resource = *submission.resource;
					StageShaderConstants submissionConstants = shadowConstants;
					submissionConstants.alphaRef = submission.alphaRef;
					if(resource.IsSkinned())
					{
						if(submission.paletteCount == 0 ||
							submission.paletteOffset + submission.paletteCount > shadowPaletteData_.size())
							continue;
						const float *palette = shadowPaletteData_.data() + submission.paletteOffset;
#if defined(PRISTON_RENDER_OPENGL)
						stageRenderer_.DrawSkinnedShadow(resource.SkinnedVertexArray(),
#else
						stageRenderer_.DrawSkinnedShadow(backend_.Context(),
							resource.SkinnedVertexBuffer(),
							resource.SkinnedIndexBuffer(),
#endif
							resource.SkinnedBatches(), palette,
							static_cast<int>(submission.paletteCount / 16), submissionConstants,
							submission.renderTime, &resource.BatchTextures());
					}
					else
					{
#if defined(PRISTON_RENDER_OPENGL)
						stageRenderer_.DrawShadow(resource.Mesh(), submissionConstants,
							submission.renderTime, &resource.BatchTextures());
#else
						stageRenderer_.DrawShadow(backend_.Context(), resource.Mesh(),
							submissionConstants, submission.renderTime, &resource.BatchTextures());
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
			stageShadowSubmissions_.clear();
			actorShadowSubmissions_.clear();
			shadowPaletteData_.clear();
		}

		void DrawPendingUi(int width, int height)
		{
			if(pendingUi_.commands.empty())
			{
				return;
			}
			uiRenderer_.Begin(backend_.Context(), width, height);
			for(size_t i = 0; i < pendingUi_.commands.size(); ++i)
			{
				const UiDrawCommand &c = pendingUi_.commands[i];
				const UiTexture *tex = (c.textureId >= 0 && c.textureId < (int)uiTextures_.size()) ? uiTextures_[c.textureId] : 0;
				uiRenderer_.SetBlendMode(c.blendMode);
				uiRenderer_.SetSamplingMode(c.samplingMode);
				uiRenderer_.SetAddressMode(c.addressU, c.addressV);
				if(c.triangles.empty())
					uiRenderer_.DrawQuad(c.dst, c.u0, c.v0, c.u1, c.v1, c.color, tex, c.additive);
				else
					uiRenderer_.DrawTriangles(c.triangles.data(), c.triangles.size(), tex);
			}
			uiRenderer_.End(backend_.Context());
			pendingUi_.Clear();
		}

		Profiling::RenderFrameMetrics frameMetrics_;
		ModernRenderBackend backend_;
		ModernFilterEffect filterEffect_;
		ModernStageRenderer stageRenderer_;
		ModernShadowMap shadowMap_;
		ModernProjectedPrimitiveRenderer projectedPrimitiveRenderer_;
		ModernTextureCache textureCache_;
		struct VisibilityFade
		{
			float opacity = 1.0f;
			std::uint64_t lastUsedFrame = 0;
			std::chrono::steady_clock::time_point lastUpdate{};
		};
		std::unordered_map<std::uint64_t, VisibilityFade> visibilityFades_;
		std::uint64_t renderFrameIndex_ = 0;
		unsigned int statisticsFrames_ = 0;
		std::uint64_t stageSubmissions_ = 0;
		std::uint64_t actorSubmissions_ = 0;
		std::uint64_t stageShadowCasters_ = 0;
		std::uint64_t actorShadowCasters_ = 0;
		std::uint64_t statisticsTestedBatches_ = 0;
		std::uint64_t statisticsRejectedBatches_ = 0;
		std::uint64_t statisticsSubmittedDraws_ = 0;
		std::uint64_t statisticsSubmittedTriangles_ = 0;
		std::uint64_t statisticsPointLightsTested_ = 0;
		std::uint64_t statisticsPointLightsSelected_ = 0;
		std::uint64_t statisticsConstantBufferUpdates_ = 0;
		std::uint64_t statisticsConstantBufferBytes_ = 0;
		std::uint64_t statisticsActorPaletteUpdates_ = 0;
		std::uint64_t statisticsActorPaletteBytes_ = 0;
		std::uint64_t statisticsTextureBindings_ = 0;
		std::uint64_t statisticsPipelineStateChanges_ = 0;
		std::uint64_t statisticsShadowCascadesUpdated_ = 0;
		std::uint64_t statisticsStageShadowCasters_ = 0;
		std::uint64_t statisticsActorShadowCasters_ = 0;
		std::uint64_t statisticsShadowDraws_ = 0;
		std::uint64_t statisticsShadowTriangles_ = 0;
		std::uint64_t statisticsStageSubmissions_ = 0;
		std::uint64_t statisticsActorSubmissions_ = 0;
		std::uint64_t statisticsDepthVisibilityQueries_ = 0;
		std::uint64_t statisticsUiCommands_ = 0;
		double statisticsRenderMs_ = 0.0;
		double statisticsMaxRenderMs_ = 0.0;
		std::chrono::steady_clock::time_point statisticsFrameStart_{};
		ModernUiRenderer uiRenderer_;
		ModernUiTextureCache uiTextureCache_;
		std::vector<const UiTexture *> uiTextures_;
		std::unordered_map<const UiTexture *, int> uiTextureIds_;
		UiDrawList pendingUi_;
		std::vector<StageShadowSubmission> stageShadowSubmissions_;
		std::vector<ActorShadowSubmission> actorShadowSubmissions_;
		std::vector<float> shadowPaletteData_;
		DirectionalShadowFrame activeShadowFrame_{};
		DirectionalShadowFrame pendingShadowFrame_{};
		POINT3D shadowSnapOrigin_{};
		float shadowMatrices_[kDirectionalShadowCascadeCount][16] = {};
		bool shadowCascadeValid_[kDirectionalShadowCascadeCount] = {};
		bool shadowFrameActive_ = false;
		bool pendingShadowFrameValid_ = false;
		bool shadowSnapOriginValid_ = false;
	};
}
}
