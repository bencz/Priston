#pragma once

#include <vector>

namespace Priston
{
namespace Render
{
	// A decoded 2D image in tightly-packed, top-down RGBA8 (R,G,B,A per pixel). This is
	// the format the UI texture caches upload directly. Backend-agnostic: no D3D/GL
	// types, so it builds for every target (Windows/WSL).
	struct DecodedImage
	{
		int width = 0;
		int height = 0;
		bool hasAlpha = false; // decoded embedded coverage; not inferred from RGB
		std::vector<unsigned char> rgba;
	};

	enum class BmpAlphaMode
	{
		Opaque, // World textures keep the separate opacity-map contract.
		UiCoverage // Use 32-bit coverage unless every byte is zero or every byte is 255.
	};

	// Decodes uncompressed truecolor TGA (16/24/32-bit, including G8 headers)
	// and indexed/truecolor BMP (8/24/32-bit, including A8/C8 headers).
	// BMP defaults to opaque. UiCoverage preserves authored 32-bit UI coverage;
	// an entirely zero fourth channel is reserved data, not an invisible image.
	// Shared by world and UI caches; rejects unsupported/truncated/oversized data
	// without changing 'out'. TGA RLE/color maps are not supported.
	bool DecodeImageFile(const char *path, DecodedImage *out, BmpAlphaMode bmpAlpha = BmpAlphaMode::Opaque);
}
}
