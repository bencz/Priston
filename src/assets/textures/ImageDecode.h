#pragma once

#include <vector>
#include <filesystem>

namespace smLib3d { struct Image; }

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
	// PNG/JPEG use the smLib3d codec, including PNG coverage; 16-bit PNG is
	// rejected rather than silently quantized to RGBA8.
	// BMP defaults to opaque. UiCoverage preserves authored 32-bit UI coverage;
	// an entirely zero fourth channel is reserved data, not an invisible image.
	// Shared by world and UI caches; rejects unsupported/truncated/oversized data
	// without changing 'out'. TGA RLE/color maps are not supported.
	bool DecodeImageFile(const char *path, DecodedImage *out, BmpAlphaMode bmpAlpha = BmpAlphaMode::Opaque);
	// Native model images use the smLib3d codec (including RLE TGA). World BMP
	// alpha remains opaque. File access and limits are shared with the UI decoder.
	bool DecodeImageFile(const std::filesystem::path &path, smLib3d::Image *out);
}
}
