#pragma once

namespace Priston
{
namespace Render
{
	// A rectangle in screen pixels (top-left origin, Y down). Shared by the 2D renderer
	// and the retained widget tree.
	struct UiRect
	{
		float x = 0.0f;
		float y = 0.0f;
		float w = 0.0f;
		float h = 0.0f;
	};

	// Screen-space vertex shared by the HUD and projected geometry.
	// position.z uses [0,1] post-projection depth on both backends.
	struct UiSpriteVertex
	{
		float position[3];
		float uv[2];
		unsigned int color;
		unsigned int specular = 0;
		// Linear fog amount: 0 keeps the shaded pixel and 1 uses
		// fogColor. HUD vertices leave both fields at their aggregate defaults.
		unsigned int fogColor = 0;
		float fogAmount = 0.0f;
		// Reciprocal homogeneous W preserves perspective-correct interpolation
		// for projected particles and CPU-transformed faces. HUD quads use 1.
		float rhw = 1.0f;
	};
}
}
