#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace Priston
{
namespace Render
{
	// GPU block formats for asset textures. BC4 stores one channel (R), BC5 two
	// (R,G) and BC7 four; each block covers 4x4 texels.
	enum class BlockFormat : std::uint8_t { BC4, BC5, BC7 };

	inline std::size_t BlockBytes(BlockFormat format)
	{
		return format == BlockFormat::BC4 ? 8u : 16u;
	}

	// Bytes of one mip level; partial edge blocks occupy a whole block.
	inline std::size_t BlockLevelBytes(BlockFormat format, int width, int height)
	{
		const auto blocksWide = static_cast<std::size_t>(width > 0 ? (width + 3) / 4 : 0);
		const auto blocksHigh = static_cast<std::size_t>(height > 0 ? (height + 3) / 4 : 0);
		return blocksWide * blocksHigh * BlockBytes(format);
	}

	// Encodes packed RGBA8 into row-major blocks; texels outside partial edge
	// blocks replicate the nearest edge texel. BC4 reads R and BC5 reads R,G.
	// BC7 keeps fully opaque texels at exactly 255 alpha. Thread-safe.
	std::vector<std::uint8_t> CompressBlocks(const std::uint8_t *rgba, int width, int height, BlockFormat format);

	// Decodes blocks back to packed RGBA8: BC4 yields (r,0,0,255) and BC5 (r,g,0,255),
	// the values a GPU samples.
	std::vector<std::uint8_t> DecompressBlocks(const std::uint8_t *blocks, int width, int height, BlockFormat format);
}
}
