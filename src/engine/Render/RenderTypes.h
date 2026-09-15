#include <cstdlib>
#include "Log/Log.h"
#pragma once

#include <chrono>
#include <cmath>
#include <vector>
#include <unordered_map>
#include <algorithm>

#include "Render/UiDrawList.h"

#if defined(PRISTON_RENDER_OPENGL)

#include "Render/opengl/OpenGLActorResources.h"
#include "Render/opengl/OpenGLFilterEffect.h"
#include "Render/opengl/OpenGLRenderBackend.h"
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
}
}

#elif defined(PRISTON_RENDER_D3D11)

#include "Render/d3d/D3D11ActorResources.h"
#include "Render/d3d/D3D11FilterEffect.h"
#include "Render/d3d/D3D11RenderBackend.h"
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
			if(!uiRenderer_.Initialize(backend_.Device()))
			{
				Shutdown();
				return false;
			}
			return true;
		}

		void Shutdown()
		{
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
			stageRenderer_.ResetStatistics();
			stageSubmissions_ = 0;
			actorSubmissions_ = 0;
			statisticsFrameStart_ = std::chrono::steady_clock::now();
			if(!backend_.BeginFrame())
				return false;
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
			return filterEffect_.BeginScene(backend_.Device(), backend_.Context(), width, height, clearColor);
		}

		void DrawMesh(const ModernStageResources &resource, const StageShaderConstants &constants,
			const FramePointLights &frameLights, DWORD renderTime, bool depthWriteEnabled)
		{
			++stageSubmissions_;
			stageRenderer_.Draw(backend_.Context(), resource.Mesh(), constants, frameLights, renderTime,
				depthWriteEnabled, &resource.BatchTextures());
		}

		void DrawMesh(const ModernActorResources &resource, const StageShaderConstants &constants,
			const FramePointLights &frameLights, const float worldAnchor[3],
			DWORD renderTime, bool depthWriteEnabled)
		{
			++actorSubmissions_;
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
					constants,
					frameLights,
					worldAnchor,
					renderTime,
					depthWriteEnabled,
					&resource.BatchTextures());
				return;
			}
			stageRenderer_.Draw(backend_.Context(), resource.Mesh(), constants, frameLights, renderTime,
				depthWriteEnabled, &resource.BatchTextures());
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
			filterEffect_.Apply(backend_.Context(), backend_.BackBufferView(), width, height);
			// The UI draws LAST, onto the composited backbuffer, alpha-blended with depth
			// off — so the HUD sits on top of the 3D + post passes, before Present.
			const std::size_t uiCommands = pendingUi_.commands.size();
			DrawPendingUi(width, height);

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
				statisticsStageSubmissions_ += stageSubmissions_;
				statisticsActorSubmissions_ += actorSubmissions_;
				statisticsDepthVisibilityQueries_ += projectedPrimitiveRenderer_.IssuedVisibilityQueries();
				statisticsUiCommands_ += uiCommands;
				statisticsRenderMs_ += renderMs;
				statisticsMaxRenderMs_ = std::max(statisticsMaxRenderMs_, renderMs);

				constexpr unsigned int kStatisticsWindow = 120;
				if(++statisticsFrames_ == kStatisticsWindow)
				{
					const double scale = 1.0 / static_cast<double>(statisticsFrames_);
					Log::getInstance()->output(LOG_DEBUG,
						"Render statistics (%u-frame average): cpuRenderMs=%.3f maxCpuRenderMs=%.3f stages=%.2f actors=%.2f worldDraws=%.2f testedBatches=%.2f rejectedBatches=%.2f submittedTris=%.2f pointLightsTested=%.2f pointLightsSelected=%.2f constantUpdates=%.2f constantKiB=%.2f paletteUpdates=%.2f paletteKiB=%.2f textureBindings=%.2f pipelineChanges=%.2f depthQueries=%.2f uiCommands=%.2f textureBytes=%llu",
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
					statisticsStageSubmissions_ = 0;
					statisticsActorSubmissions_ = 0;
					statisticsDepthVisibilityQueries_ = 0;
					statisticsUiCommands_ = 0;
					statisticsRenderMs_ = 0.0;
					statisticsMaxRenderMs_ = 0.0;
				}
			}
			backend_.EndFrame();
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

		ModernRenderBackend backend_;
		ModernFilterEffect filterEffect_;
		ModernStageRenderer stageRenderer_;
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
	};
}
}
