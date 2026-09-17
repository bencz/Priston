#include "presentation/ui/UiBitmapFont.h"

#include <stdio.h>
#include <string.h>

#include "core/diagnostics/Log.h"

namespace Priston
{
namespace Render
{
	namespace
	{
		const float kFontHeightPixels = 26.0f; // DFONT_HEIGHT_PIXEL in the original client
		const float kSpaceAdvancePixels = 16.0f;

		// On-disk record layout of FontImagePos.dat: int IsCh; int width; 4x float UV.
		struct RawGlyph
		{
			int isCh;
			int widthPixels;
			float u0, v0, u1, v1;
		};
	}

	bool UiBitmapFont::Load(const char *atlasPath, const char *datPath)
	{
		loaded_ = false;
		memset(normal_, 0, sizeof(normal_));
		memset(special_, 0, sizeof(special_));

		if(!DecodeImageFile(atlasPath, &atlas_) || atlas_.rgba.empty())
		{
			Log::getInstance()->output(LOG_ERROR, "Font atlas decode failed: %s", atlasPath ? atlasPath : "(null)");
			return false;
		}

		FILE *fp = fopen(datPath, "rb");
		if(!fp)
		{
			Log::getInstance()->output(LOG_ERROR, "Font table open failed: %s", datPath ? datPath : "(null)");
			return false;
		}
		RawGlyph rawNormal[126];
		RawGlyph rawSpecial[10];
		size_t n1 = fread(rawNormal, sizeof(RawGlyph), 126, fp);
		size_t n2 = fread(rawSpecial, sizeof(RawGlyph), 10, fp);
		fclose(fp);
		if(n1 != 126 || n2 != 10)
		{
			Log::getInstance()->output(LOG_ERROR, "Font table short read: %s (%u/%u)", datPath, (unsigned)n1, (unsigned)n2);
			return false;
		}

		for(int i = 0; i < 126; ++i)
		{
			normal_[i].present = rawNormal[i].isCh;
			normal_[i].widthPixels = rawNormal[i].widthPixels;
			normal_[i].u0 = rawNormal[i].u0;
			normal_[i].v0 = rawNormal[i].v0;
			normal_[i].u1 = rawNormal[i].u1;
			normal_[i].v1 = rawNormal[i].v1;
		}
		for(int i = 0; i < 10; ++i)
		{
			special_[i].present = rawSpecial[i].isCh;
			special_[i].widthPixels = rawSpecial[i].widthPixels;
			special_[i].u0 = rawSpecial[i].u0;
			special_[i].v0 = rawSpecial[i].v0;
			special_[i].u1 = rawSpecial[i].u1;
			special_[i].v1 = rawSpecial[i].v1;
		}

		loaded_ = true;
		return true;
	}

	float UiBitmapFont::LineHeight(float ratio) const
	{
		return kFontHeightPixels * ratio;
	}

	float UiBitmapFont::MeasureWidth(const char *text, float ratio) const
	{
		if(!text)
			return 0.0f;
		float width = 0.0f;
		for(const unsigned char *p = (const unsigned char *)text; *p; ++p)
		{
			unsigned char c = *p;
			if(c == ' ')
			{
				const float spaceAdvance = normal_[c].present && normal_[c].widthPixels > 0 ? float(normal_[c].widthPixels) : kSpaceAdvancePixels;
				width += spaceAdvance * ratio;
				continue;
			}
			if(c >= 126 || !normal_[c].present)
				continue;
			width += normal_[c].widthPixels * ratio;
		}
		return width;
	}

	float UiBitmapFont::BuildQuads(const char *text, float x, float y, float ratio, std::vector<UiGlyphQuad> &out) const
	{
		if(!text)
			return x;
		float pen = x;
		float height = kFontHeightPixels * ratio;
		for(const unsigned char *p = (const unsigned char *)text; *p; ++p)
		{
			unsigned char c = *p;
			if(c == ' ')
			{
				const float spaceAdvance = normal_[c].present && normal_[c].widthPixels > 0 ? float(normal_[c].widthPixels) : kSpaceAdvancePixels;
				pen += spaceAdvance * ratio;
				continue;
			}
			if(c >= 126 || !normal_[c].present)
				continue;
			const Glyph &g = normal_[c];
			float width = g.widthPixels * ratio;
			UiGlyphQuad quad;
			quad.dst.x = pen;
			quad.dst.y = y;
			quad.dst.w = width;
			quad.dst.h = height;
			quad.u0 = g.u0;
			quad.v0 = g.v0;
			quad.u1 = g.u1;
			quad.v1 = g.v1;
			out.push_back(quad);
			pen += width;
		}
		return pen;
	}
}
}
