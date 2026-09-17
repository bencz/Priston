#pragma once

#include <vector>

#include "assets/textures/ImageDecode.h"
#include "presentation/ui/UiSprite.h"

namespace Priston
{
namespace Render
{
	// One positioned glyph: a destination rect plus its atlas UV rect. The caller draws
	// these with the font atlas texture bound.
	struct UiGlyphQuad
	{
		UiRect dst;
		float u0, v0, u1, v1;
	};

	// The Priston "Bellatra" bitmap font: a texture atlas (FontImage.tga) + a binary
	// glyph table (FontImagePos.dat) of per-character width and atlas UVs. Backend-
	// agnostic: it produces UiGlyphQuads; the UI context uploads the atlas and draws.
	class UiBitmapFont
	{
	public:
		// Loads the atlas image + the .dat glyph table. Returns false if either is
		// missing or malformed (the caller may then fall back to the embedded font).
		bool Load(const char *atlasPath, const char *datPath);
		bool Loaded() const { return loaded_; }

		float LineHeight(float ratio) const;
		float MeasureWidth(const char *text, float ratio) const;

		// Appends one quad per drawable glyph of 'text' starting at (x, y), scaled by
		// 'ratio'. Returns the pen X after the last glyph (for layout/centering).
		float BuildQuads(const char *text, float x, float y, float ratio, std::vector<UiGlyphQuad> &out) const;

		// The decoded atlas pixels (RGBA), for the UI context to upload once.
		const DecodedImage &Atlas() const { return atlas_; }

	private:
		struct Glyph
		{
			int present;
			int widthPixels;
			float u0, v0, u1, v1;
		};

		bool loaded_ = false;
		DecodedImage atlas_;
		Glyph normal_[126]{};
		Glyph special_[10]{};
	};
}
}
