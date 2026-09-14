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

	// Screen-space vertex shared by the HUD and the D3D7 XYZRHW compatibility
	// path. position.z keeps the original D3D [0,1] post-projection depth.
	struct UiSpriteVertex
	{
		float position[3];
		float uv[2];
		unsigned int color;
		unsigned int specular = 0;
		// Linear fixed-function fog amount: 0 keeps the shaded pixel and 1 uses
		// fogColor. HUD vertices leave both fields at their aggregate defaults.
		unsigned int fogColor = 0;
		float fogAmount = 0.0f;
		// D3D7 pre-transformed vertices carry reciprocal homogeneous W.  Keeping it
		// lets the modern rasterizer reproduce perspective-correct interpolation for
		// projected particles and legacy object faces. Retained HUD quads use 1.
		float rhw = 1.0f;
	};
}
}
