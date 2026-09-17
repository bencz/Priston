#pragma once

#include <vector>
#include <utility>

#include "presentation/ui/UiSprite.h"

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
		// Empty for the common axis-aligned quad. Legacy D3DTLVERTEX callers can
		// provide an already triangulated screen-space mesh without losing rotated
		// or fan-shaped geometry in the Direct3D 7 compatibility bridge.
		std::vector<UiSpriteVertex> triangles;
	};

	// A frame's worth of UI draw commands, rebuilt each frame from the widget tree.
	struct UiDrawList
	{
		std::vector<UiDrawCommand> commands;

		void Clear() { commands.clear(); }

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
			UiDrawCommand cmd = {};
			cmd.textureId = textureId;
			cmd.blendMode = blendMode;
			cmd.samplingMode = samplingMode;
			cmd.addressU = addressU;
			cmd.addressV = addressV;
			cmd.triangles.assign(vertices, vertices + count);
			commands.push_back(std::move(cmd));
		}
	};
}
}
