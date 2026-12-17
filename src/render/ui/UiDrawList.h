#pragma once

#include <vector>
#include <utility>

#include "render/ui/UiSprite.h"

namespace Priston
{
namespace Render
{
	enum class UiBlendMode
	{
		Opaque,
		Alpha,
		Color,
		Shadow,
		Lamp,
		AddColor,
		InverseShadow
	};

	enum class UiDepthMode
	{
		Off,
		Read,
		ReadWrite
	};

	enum class UiSamplingMode
	{
		Point,
		Linear
	};

	enum class UiAddressMode
	{
		Wrap,
		Mirror,
		Clamp
	};

	// One batched 2D draw item produced by the widget tree and consumed by the active
	// backend's UI renderer. 'textureId' indexes a texture registered with the render
	// system (-1 = solid colour, tint only). This keeps the widget layer free of any
	// backend texture handles.
	struct UiDrawCommand
	{
		int textureId;
		UiRect dst;
		float u0, v0, u1, v1;
		unsigned int color;
		float additive = 0.0f;
		UiBlendMode blendMode = UiBlendMode::Alpha;
		UiSamplingMode samplingMode = UiSamplingMode::Point;
		UiAddressMode addressU = UiAddressMode::Clamp;
		UiAddressMode addressV = UiAddressMode::Clamp;
		// The list's vertices this command draws; none for the common axis-aligned quad. ScreenVertex callers can
		// provide an already triangulated screen-space mesh without losing rotated or fan-shaped geometry in the game
		// rendering bridge.
		std::size_t firstVertex = 0, vertexCount = 0;
	};

	// A frame's worth of UI draw commands, rebuilt each frame from the widget tree. The commands' triangles share one
	// vertex array, and triangles of the same texture and state that follow each other are one command.
	struct UiDrawList
	{
		std::vector<UiDrawCommand> commands;
		std::vector<UiSpriteVertex> vertices;

		void Clear()
		{
			commands.clear();
			vertices.clear();
		}

		// Another list's commands after this one's, its vertices with them.
		void Append(const UiDrawList &other)
		{
			const std::size_t offset = vertices.size();
			vertices.insert(vertices.end(), other.vertices.begin(), other.vertices.end());
			const std::size_t first = commands.size();
			commands.insert(commands.end(), other.commands.begin(), other.commands.end());
			for(std::size_t index = first; index < commands.size(); ++index)
				if(commands[index].vertexCount)
					commands[index].firstVertex += offset;
		}

		void Add(int textureId, const UiRect &dst, float u0, float v0, float u1, float v1, unsigned int color, float additive = 0.0f)
		{
			UiDrawCommand cmd;
			cmd.textureId = textureId;
			cmd.dst = dst;
			cmd.u0 = u0;
			cmd.v0 = v0;
			cmd.u1 = u1;
			cmd.v1 = v1;
			cmd.color = color;
			cmd.additive = additive;
			commands.push_back(cmd);
		}

		// Convenience for a full-texture (or solid, textureId<0) quad.
		void AddRect(int textureId, const UiRect &dst, unsigned int color)
		{
			Add(textureId, dst, 0.0f, 0.0f, 1.0f, 1.0f, color);
		}

		void AddTriangles(int textureId, const UiSpriteVertex *vertices, std::size_t count,
			UiBlendMode blendMode = UiBlendMode::Alpha,
			UiSamplingMode samplingMode = UiSamplingMode::Point,
			UiAddressMode addressU = UiAddressMode::Clamp,
			UiAddressMode addressV = UiAddressMode::Clamp)
		{
			if(!vertices || count == 0 || count % 3 != 0)
				return;
			const std::size_t first = this->vertices.size();
			this->vertices.insert(this->vertices.end(), vertices, vertices + count);
			if(!commands.empty())
			{
				UiDrawCommand &last = commands.back();
				if(last.vertexCount && last.firstVertex + last.vertexCount == first && last.textureId == textureId &&
					last.blendMode == blendMode && last.samplingMode == samplingMode && last.addressU == addressU &&
					last.addressV == addressV)
				{
					last.vertexCount += count;
					return;
				}
			}
			UiDrawCommand cmd = {};
			cmd.textureId = textureId;
			cmd.blendMode = blendMode;
			cmd.samplingMode = samplingMode;
			cmd.addressU = addressU;
			cmd.addressV = addressV;
			cmd.firstVertex = first;
			cmd.vertexCount = count;
			commands.push_back(cmd);
		}
	};
}
}
