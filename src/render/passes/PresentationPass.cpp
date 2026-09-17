#include "render/scene/RenderSystem.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace Priston
{
namespace Render
{
	void ModernRenderSystem::DrawPendingUi(int width, int height)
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

	void ModernRenderSystem::ClearDepth()
	{
		sceneCommands_.AddClearDepth();
		if(!sceneCaptureActive_)
			FlushWorld();
	}

	bool ModernRenderSystem::ClearScene(int width, int height, const float clearColor[4])
	{
		FlushWorld();
		const bool ready = filterEffect_.BeginScene(
			backend_.Device(), backend_.Context(), width, height, clearColor);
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
			backend_.Device(), const_cast<UiTexture *>(uiTextures_[id]), rgba, width, height);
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
		DrawPendingUi(width, height);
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
		if(width <= 0 || height <= 0)
			return 1.0f;
		FlushWorld();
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
}
}
