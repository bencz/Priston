#pragma once

#include "assets/textures/BlockCompression.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace Priston
{
namespace Render
{
	struct EncodedTextureLevel
	{
		int width = 0;
		int height = 0;
		std::vector<std::uint8_t> bytes;
	};

	// A complete mip chain ready for upload: packed RGBA8 rows or GPU blocks.
	struct EncodedTexture
	{
		bool compressed = false;
		BlockFormat format = BlockFormat::BC7;
		bool srgb = false;
		std::vector<EncodedTextureLevel> levels;

		std::size_t Bytes() const
		{
			std::size_t bytes = 0;
			for(const auto &level : levels) bytes += level.bytes.size();
			return bytes;
		}
	};

	std::uint64_t HashBytes(const std::uint8_t *bytes, std::size_t size, std::uint64_t seed = 0);

	// DDS (DX10 header) with BC4/BC5/BC7 levels down to 1x1, or RGBA8 levels from the base (a Priston color chain,
	// uploaded as decoded). The digest of the source, usage and encoder is stored in the header; a file with another
	// digest, version, format or size is rejected.
	bool WriteCompressedTexture(const std::filesystem::path &path, const EncodedTexture &texture, std::uint64_t digest);
	bool ReadCompressedTexture(const std::filesystem::path &path, std::uint64_t digest, EncodedTexture *texture);
}
}
