#include "render/scene/RenderSystem.h"
#include "render/shared/VisibilityQueries.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace Priston
{
namespace Render
{
	void ModernRenderSystem::DrawPendingUi(int width, int height, bool linearOutput)
	{
		if(pendingUi_.commands.empty())
		{
			return;
		}
		uiRenderer_.Begin(backend_.Context(), width, height, linearOutput);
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

	void ModernRenderSystem::ClearDepth()
	{
		sceneCommands_.AddClearDepth();
		if(!sceneCaptureActive_)
			FlushWorld();
	}

	bool ModernRenderSystem::ClearScene(int width, int height, const float clearColor[4])
	{
		FlushWorld();
		// The frame keeps the scene size BeginFrame chose (RenderScale).
		const bool scaled = sceneWidth_ > 0 && sceneHeight_ > 0 && width == outputWidth_ && height == outputHeight_;
		const bool ready = filterEffect_.BeginScene(backend_.Device(), backend_.Context(),
			scaled ? sceneWidth_ : width, scaled ? sceneHeight_ : height, clearColor);
		sceneCaptureActive_ = sceneCaptureActive_ && ready;
		return ready;
	}

	void ModernRenderSystem::SetScissorRect(bool enabled, int left, int top, int right, int bottom)
	{
		sceneCommands_.AddScissor({enabled, left, top, right, bottom});
		if(!sceneCaptureActive_)
			FlushWorld();
	}

	int ModernRenderSystem::LoadUiTexture(const char *path)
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

	int ModernRenderSystem::LoadUiTextureWithOpacity(const char *path, const char *opacityPath)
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

	int ModernRenderSystem::CreateUiTexture(const char *key, const unsigned char *rgba, int width, int height)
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

	bool ModernRenderSystem::UpdateUiTexture(int id, const unsigned char *rgba, int width, int height)
	{
		if(id < 0 || id >= (int)uiTextures_.size() || !uiTextures_[id])
			return false;
		// Projected/screen draws must sample the old pixels before this mutable
		// atlas/texture is updated. Deferred HUD keeps its existing latest-data policy.
		FlushWorld();
		return uiTextureCache_.UpdateFromRgba(
			backend_.Device(), backend_.Context(), const_cast<UiTexture *>(uiTextures_[id]), rgba, width, height);
	}

	bool ModernRenderSystem::UiTextureSize(int id, int *width, int *height) const
	{
		if(id < 0 || id >= (int)uiTextures_.size() || !uiTextures_[id])
			return false;
		if(width)
			*width = uiTextures_[id]->width;
		if(height)
			*height = uiTextures_[id]->height;
		return true;
	}

	void ModernRenderSystem::SubmitUi(const UiDrawList *list)
	{
		if(!list || list->commands.empty())
			return;
		pendingUi_.commands.insert(pendingUi_.commands.end(), list->commands.begin(), list->commands.end());
	}

	void ModernRenderSystem::FlushUi(int width, int height)
	{
		FlushWorld();
		// HUD flushed into the scene before a portrait is an overlay.
		if(worldReplayed_ && !pendingUi_.commands.empty())
			CaptureWorldLayer();
		float scaleX = 1.0f, scaleY = 1.0f;
		SceneScale(&scaleX, &scaleY);
		if(scaleX != 1.0f || scaleY != 1.0f)
			for(auto &command : pendingUi_.commands)
			{
				command.dst.x *= scaleX;
				command.dst.w *= scaleX;
				command.dst.y *= scaleY;
				command.dst.h *= scaleY;
				for(auto &vertex : command.triangles)
				{
					vertex.position[0] *= scaleX;
					vertex.position[1] *= scaleY;
				}
			}
		DrawPendingUi(std::max(1, static_cast<int>(std::lround(width * scaleX))),
			std::max(1, static_cast<int>(std::lround(height * scaleY))), filterEffect_.SceneLinear());
	}

	void ModernRenderSystem::SceneScale(float *x, float *y) const
	{
		const bool scene = sceneCaptureActive_ && !filterEffect_.OverlayTargetActive();
		*x = scene && outputWidth_ > 0 ? static_cast<float>(sceneWidth_) / static_cast<float>(outputWidth_) : 1.0f;
		*y = scene && outputHeight_ > 0 ? static_cast<float>(sceneHeight_) / static_cast<float>(outputHeight_) : 1.0f;
	}

	bool ModernRenderSystem::ReadSceneColor(std::vector<unsigned char> &rgba, int &width, int &height)
	{
		if(renderingFailed_) return false;
		FlushWorld();
		return filterEffect_.ReadScene(backend_.Device(), backend_.Context(), rgba, width, height);
	}

	void ModernRenderSystem::DrawScreenTriangles(int textureId, const UiSpriteVertex* vertices, std::size_t count,
			UiBlendMode blendMode, UiDepthMode depthMode, UiSamplingMode samplingMode,
			UiAddressMode addressU, UiAddressMode addressV,
			float alphaRef, int width, int height)
	{
		if(!vertices || count == 0 || count % 3 != 0 || width <= 0 || height <= 0)
			return;
		SceneCommands::Screen command;
		command.texture = textureId >= 0 && textureId < static_cast<int>(uiTextures_.size())
			? uiTextures_[textureId] : nullptr;
		command.blend = blendMode;
		command.depth = depthMode;
		command.sampling = samplingMode;
		command.addressU = addressU;
		command.addressV = addressV;
		command.alphaRef = alphaRef;
		command.width = width;
		command.height = height;
		sceneCommands_.AddScreen(command, vertices, count);
		if(!sceneCaptureActive_)
			FlushWorld();
	}

	void ModernRenderSystem::DrawProjectedTriangles(const ProjectedPrimitiveVertex *vertices, std::size_t count,
			const int textureIds[kMaxMaterialTextureStages], const ProjectedPrimitiveState &state,
			UiBlendMode blendMode, UiDepthMode depthMode, float alphaRef, int width, int height)
	{
		if(!vertices || count == 0 || count % 3 != 0 || width <= 0 || height <= 0)
			return;
		SceneCommands::Projected command;
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			const int id = textureIds ? textureIds[stage] : -1;
			if(id >= 0 && id < static_cast<int>(uiTextures_.size()))
				command.textures[stage] = uiTextures_[id];
		}
		command.state = state;
		command.blend = blendMode;
		command.depth = depthMode;
		command.alphaRef = alphaRef;
		command.width = width;
		command.height = height;
		sceneCommands_.AddProjected(command, vertices, count);
		if(!sceneCaptureActive_)
			FlushWorld();
	}

	float ModernRenderSystem::TestDepthVisibility(std::uint64_t key, float centerX, float centerY,
			float depth, int width, int height)
	{
		DepthVisibilityProbe probe;
		probe.key = key;
		probe.centerX = centerX;
		probe.centerY = centerY;
		probe.depth = std::clamp(depth, 0.0f, 1.0f);
		probe.width = width;
		probe.height = height;
		probe.expectedSamples = 64.0f * static_cast<float>(filterEffect_.SampleCount());
		if(!probe.Valid())
			return 0.0f;
		const auto request = projectedPrimitiveRenderer_.PrepareDepthVisibility(backend_.Context(), key);
		if(request.issue)
			sceneCommands_.AddVisibility(probe);
		if(!sceneCaptureActive_)
			FlushWorld();
		const float coverage = request.coverage;
		const auto now = std::chrono::steady_clock::now();
		auto inserted = visibilityFades_.emplace(key, VisibilityFade{});
		VisibilityFade &fade = inserted.first->second;
		if(inserted.second)
			fade.lastUpdate = now;
		const float elapsed = std::clamp(
			std::chrono::duration<float>(now - fade.lastUpdate).count(), 0.0f, 0.1f);
		fade.opacity = ResolveVisibilityOpacity(fade.opacity, coverage, elapsed);
		fade.lastUpdate = now;
		fade.lastUsedFrame = renderFrameIndex_;
		return std::clamp(fade.opacity, 0.0f, 1.0f);
	}
}
}
