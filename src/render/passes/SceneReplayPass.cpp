#include "render/scene/RenderSystem.h"

namespace Priston::Render
{
	void ModernRenderSystem::ReplayWorldSnapshot(std::size_t index)
	{
		const auto &snapshot = worldFrameResources_.Get(index);
		if(snapshot.skinnedGeometry)
		{
			stageRenderer_.DrawSkinned(backend_.Context(),
#if defined(PRISTON_RENDER_OPENGL)
				snapshot.skinnedGeometry->vertexArray,
#else
				snapshot.skinnedGeometry->vertexBuffer, snapshot.skinnedGeometry->indexBuffer,
#endif
				snapshot.batches, snapshot.palette.data(), snapshot.boneLighting.data(),
				static_cast<int>(snapshot.boneLighting.size()), snapshot.constants,
				snapshot.lights, snapshot.worldAnchor, snapshot.depthWrite, &snapshot.textures);
		}
		else
			stageRenderer_.Draw(backend_.Context(), snapshot.mesh, snapshot.constants,
				snapshot.lights, snapshot.batches, snapshot.depthWrite, &snapshot.textures);
	}

	void ModernRenderSystem::FlushWorld()
	{
		if(sceneCommands_.Entries().empty())
			return;
		++sceneReplaySegments_;
		sceneReplayedCommands_ += sceneCommands_.Entries().size();
		sceneCapturedVertexBytes_ += sceneCommands_.VertexBytes();
		for(const auto &entry : sceneCommands_.Entries())
		{
			switch(entry.kind)
			{
			case SceneCommands::Kind::World:
				ReplayWorldSnapshot(entry.index);
				break;
			case SceneCommands::Kind::Screen:
			{
				const auto &command = sceneCommands_.GetScreen(entry.index);
				uiRenderer_.Begin(backend_.Context(), command.width, command.height);
				uiRenderer_.SetBlendMode(command.blend);
				uiRenderer_.SetDepthMode(command.depth);
				uiRenderer_.SetSamplingMode(command.sampling);
				uiRenderer_.SetAddressMode(command.addressU, command.addressV);
				uiRenderer_.SetAlphaRef(command.alphaRef);
				uiRenderer_.DrawTriangles(sceneCommands_.Vertices(command), command.count, command.texture);
				uiRenderer_.End(backend_.Context());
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
		sceneCommands_.Clear();
		worldFrameResources_.Clear();
	}
}
