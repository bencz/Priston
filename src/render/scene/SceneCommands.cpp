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

	void SceneCommands::Clear()
	{
		entries_.clear();
		screens_.clear();
		projected_.clear();
		scissors_.clear();
		visibility_.clear();
		screenVertices_.clear();
		projectedVertices_.clear();
	}

	std::size_t SceneCommands::VertexBytes() const
	{
		return screenVertices_.size() * sizeof(UiSpriteVertex) +
			projectedVertices_.size() * sizeof(ProjectedPrimitiveVertex);
	}
}
