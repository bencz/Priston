#include "render/scene/SceneCommands.h"

namespace Priston::Render
{
	void SceneCommands::AddWorld(std::size_t snapshotIndex)
	{
		entries_.push_back({Kind::World, snapshotIndex});
	}

	void SceneCommands::AddScreen(Screen command, const UiSpriteVertex *vertices, std::size_t count)
	{
		command.offset = screenVertices_.size();
		command.count = count;
		screenVertices_.insert(screenVertices_.end(), vertices, vertices + count);
		screens_.push_back(command);
		entries_.push_back({Kind::Screen, screens_.size() - 1});
	}

	void SceneCommands::AddProjected(Projected command, const ProjectedPrimitiveVertex *vertices, std::size_t count)
	{
		command.offset = projectedVertices_.size();
		command.count = count;
		projectedVertices_.insert(projectedVertices_.end(), vertices, vertices + count);
		projected_.push_back(command);
		entries_.push_back({Kind::Projected, projected_.size() - 1});
	}

	bool SceneCommands::Projected::SameDraw(const Projected &next) const
	{
		return next.offset == offset + count && SameState(next);
	}

	bool SceneCommands::Projected::Commutative() const
	{
		return depth != UiDepthMode::ReadWrite && (blend == UiBlendMode::Lamp || blend == UiBlendMode::AddColor ||
			blend == UiBlendMode::Shadow || blend == UiBlendMode::InverseShadow);
	}

	bool SceneCommands::Projected::SameState(const Projected &next) const
	{
		if(next.blend != blend || next.depth != depth || next.alphaRef != alphaRef ||
			next.width != width || next.height != height || next.state.outline != state.outline ||
			next.state.cullMode != state.cullMode)
			return false;
		for(unsigned int channel = 0; channel < 4; ++channel)
			if(next.state.outlineColor[channel] != state.outlineColor[channel])
				return false;
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			const ProjectedTextureStage &a = state.textureStages[stage], &b = next.state.textureStages[stage];
			if(next.textures[stage] != textures[stage] || a.enabled != b.enabled || a.colorOperation != b.colorOperation ||
				a.sampling != b.sampling || a.addressU != b.addressU || a.addressV != b.addressV)
				return false;
		}
		return true;
	}

	void SceneCommands::AddClearDepth()
	{
		entries_.push_back({Kind::ClearDepth, 0});
	}

	void SceneCommands::AddScissor(Scissor command)
	{
		scissors_.push_back(command);
		entries_.push_back({Kind::Scissor, scissors_.size() - 1});
	}

	void SceneCommands::AddVisibility(DepthVisibilityProbe command)
	{
		visibility_.push_back(command);
		entries_.push_back({Kind::Visibility, visibility_.size() - 1});
	}

	void SceneCommands::AddRain(Rain command, const RainSplashVertex *splashes, std::size_t count)
	{
		command.offset = splashVertices_.size();
		command.count = splashes ? count : 0;
		if(splashes)
			splashVertices_.insert(splashVertices_.end(), splashes, splashes + count);
		rain_.push_back(command);
		entries_.push_back({Kind::Rain, rain_.size() - 1});
	}

	void SceneCommands::Clear()
	{
		entries_.clear();
		screens_.clear();
		projected_.clear();
		scissors_.clear();
		visibility_.clear();
		rain_.clear();
		splashVertices_.clear();
		screenVertices_.clear();
		projectedVertices_.clear();
	}

	std::size_t SceneCommands::VertexBytes() const
	{
		return screenVertices_.size() * sizeof(UiSpriteVertex) +
			projectedVertices_.size() * sizeof(ProjectedPrimitiveVertex) + splashVertices_.size() * sizeof(RainSplashVertex);
	}
}
