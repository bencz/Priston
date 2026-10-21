#include "assets/textures/BlockCompression.h"

#include <basisu/transcoder/basisu_transcoder.h>
#include <basisu/transcoder/basisu_transcoder_internal.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <mutex>

namespace Priston
{
namespace Render
{
	namespace
	{
		using Values = std::array<std::uint8_t, 16>;

		struct Bc4Candidate
		{
			int e0 = 0;
			int e1 = 0;
			float error = std::numeric_limits<float>::max();
			std::array<std::uint8_t, 16> codes{};
		};

		// Palette of a BC4 block as the GPU decodes it: eight interpolants when
		// e0 > e1, otherwise six plus exact 0 and 255.
		void Bc4Palette(int e0, int e1, float palette[8])
		{
			palette[0] = static_cast<float>(e0);
			palette[1] = static_cast<float>(e1);
			if(e0 > e1)
				for(int code = 2; code < 8; ++code)
					palette[code] = ((8 - code) * e0 + (code - 1) * e1) / 7.0f;
			else
			{
				for(int code = 2; code < 6; ++code)
					palette[code] = ((6 - code) * e0 + (code - 1) * e1) / 5.0f;
				palette[6] = 0.0f;
				palette[7] = 255.0f;
			}
		}

		// Position of each code between e0 (0) and e1 (1); negative for the fixed codes.
		float Bc4Weight(bool eightValues, int code)
		{
			if(code == 0) return 0.0f;
			if(code == 1) return 1.0f;
			if(eightValues) return (code - 1) / 7.0f;
			return code < 6 ? (code - 1) / 5.0f : -1.0f;
		}

		void Evaluate(const Values &values, Bc4Candidate &candidate)
		{
			float palette[8];
			Bc4Palette(candidate.e0, candidate.e1, palette);
			const int codes = 8;
			candidate.error = 0.0f;
			for(int texel = 0; texel < 16; ++texel)
			{
				float best = std::numeric_limits<float>::max();
				int bestCode = 0;
				for(int code = 0; code < codes; ++code)
				{
					const float difference = palette[code] - values[texel];
					const float error = difference * difference;
					if(error < best)
					{
						best = error;
						bestCode = code;
					}
				}
				candidate.codes[texel] = static_cast<std::uint8_t>(bestCode);
				candidate.error += best;
			}
		}

		// Least-squares endpoints for the current code assignment.
		bool Refine(const Values &values, const Bc4Candidate &from, bool eightValues, int *e0, int *e1)
		{
			double a = 0, b = 0, c = 0, x = 0, y = 0;
			for(int texel = 0; texel < 16; ++texel)
			{
				const float weight = Bc4Weight(eightValues, from.codes[texel]);
				if(weight < 0.0f) continue;
				const double w0 = 1.0 - weight, w1 = weight;
				a += w0 * w0;
				b += w0 * w1;
				c += w1 * w1;
				x += w0 * values[texel];
				y += w1 * values[texel];
			}
			const double determinant = a * c - b * b;
			if(std::fabs(determinant) < 1e-9) return false;
			*e0 = std::clamp(static_cast<int>(std::lround((x * c - y * b) / determinant)), 0, 255);
			*e1 = std::clamp(static_cast<int>(std::lround((y * a - x * b) / determinant)), 0, 255);
			return true;
		}

		void Consider(const Values &values, int e0, int e1, bool eightValues, Bc4Candidate &best)
		{
			e0 = std::clamp(e0, 0, 255);
			e1 = std::clamp(e1, 0, 255);
			if(eightValues ? e0 <= e1 : e0 > e1) return;
			Bc4Candidate candidate;
			candidate.e0 = e0;
			candidate.e1 = e1;
			Evaluate(values, candidate);
			if(candidate.error < best.error) best = candidate;
		}

		void SearchMode(const Values &values, int low, int high, bool eightValues, Bc4Candidate &best)
		{
			Bc4Candidate mode;
			if(eightValues)
			{
				if(high == low) return;
				Consider(values, high, low, true, mode);
			}
			else
				Consider(values, low, high, false, mode);
			for(int pass = 0; pass < 2 && mode.error > 0.0f; ++pass)
			{
				int e0 = 0, e1 = 0;
				if(!Refine(values, mode, eightValues, &e0, &e1)) break;
				if(eightValues && e0 == e1) e0 < 255 ? ++e0 : --e1;
				if(eightValues ? e0 < e1 : e0 > e1) std::swap(e0, e1);
				const float previous = mode.error;
				Consider(values, e0, e1, eightValues, mode);
				if(!(mode.error < previous)) break;
			}
			const int centre0 = mode.e0, centre1 = mode.e1;
			for(int d0 = -1; d0 <= 1 && mode.error > 0.0f; ++d0)
				for(int d1 = -1; d1 <= 1; ++d1)
					if(d0 || d1) Consider(values, centre0 + d0, centre1 + d1, eightValues, mode);
			if(mode.error < best.error) best = mode;
		}

		void EncodeBc4(const Values &values, std::uint8_t *block)
		{
			const auto [low, high] = std::minmax_element(values.begin(), values.end());
			Bc4Candidate best;
			if(*low == *high)
			{
				best.e0 = best.e1 = *low;
				best.error = 0.0f;
			}
			else
			{
				SearchMode(values, *low, *high, true, best);
				int innerLow = 255, innerHigh = 0;
				for(const auto value : values)
					if(value != 0 && value != 255)
					{
						innerLow = std::min<int>(innerLow, value);
						innerHigh = std::max<int>(innerHigh, value);
					}
				if(innerLow > innerHigh) innerLow = innerHigh = *low == 0 ? 0 : 255;
				if(best.error > 0.0f) SearchMode(values, innerLow, innerHigh, false, best);
			}
			block[0] = static_cast<std::uint8_t>(best.e0);
			block[1] = static_cast<std::uint8_t>(best.e1);
			std::uint64_t bits = 0;
			for(int texel = 0; texel < 16; ++texel)
				bits |= static_cast<std::uint64_t>(best.codes[texel] & 7u) << (3 * texel);
			for(int byte = 0; byte < 6; ++byte)
				block[2 + byte] = static_cast<std::uint8_t>(bits >> (8 * byte));
		}

		void DecodeBc4(const std::uint8_t *block, std::uint8_t values[16])
		{
			float palette[8];
			Bc4Palette(block[0], block[1], palette);
			std::uint64_t bits = 0;
			for(int byte = 0; byte < 6; ++byte)
				bits |= static_cast<std::uint64_t>(block[2 + byte]) << (8 * byte);
			for(int texel = 0; texel < 16; ++texel)
				values[texel] = static_cast<std::uint8_t>(std::lround(palette[(bits >> (3 * texel)) & 7u]));
		}

		// Flags of the partially analytical preset without mode 6 p-bit optimization,
		// which may store 254 for opaque alpha.
		constexpr std::uint32_t kBc7Flags = basist::bc7f::cPackBC7FlagDefaultPartiallyAnalytical &
			~static_cast<std::uint32_t>(basist::bc7f::cPackBC7FlagPBitOptMode6);

		void InitializeEncoder()
		{
			static std::once_flag once;
			std::call_once(once, [] {
				basist::basisu_transcoder_init();
				basist::bc7f::init();
			});
		}

		void GatherBlock(const std::uint8_t *rgba, int width, int height, int blockX, int blockY, std::uint8_t out[64])
		{
			for(int y = 0; y < 4; ++y)
				for(int x = 0; x < 4; ++x)
				{
					const int sourceX = std::min(blockX * 4 + x, width - 1);
					const int sourceY = std::min(blockY * 4 + y, height - 1);
					std::memcpy(out + (y * 4 + x) * 4, rgba + (static_cast<std::size_t>(sourceY) * width + sourceX) * 4, 4);
				}
		}
	}

	std::vector<std::uint8_t> CompressBlocks(const std::uint8_t *rgba, int width, int height, BlockFormat format)
	{
		std::vector<std::uint8_t> blocks(BlockLevelBytes(format, width, height));
		if(!rgba || blocks.empty()) return blocks;
		if(format == BlockFormat::BC7) InitializeEncoder();
		const int blocksWide = (width + 3) / 4, blocksHigh = (height + 3) / 4;
		const std::size_t stride = BlockBytes(format);
		std::uint8_t texels[64];
		for(int blockY = 0; blockY < blocksHigh; ++blockY)
			for(int blockX = 0; blockX < blocksWide; ++blockX)
			{
				GatherBlock(rgba, width, height, blockX, blockY, texels);
				std::uint8_t *block = blocks.data() + (static_cast<std::size_t>(blockY) * blocksWide + blockX) * stride;
				if(format == BlockFormat::BC7)
				{
					basist::bc7f::fast_pack_bc7_auto_rgba(block, reinterpret_cast<const basist::color_rgba *>(texels), kBc7Flags);
					continue;
				}
				for(int channel = 0; channel < (format == BlockFormat::BC5 ? 2 : 1); ++channel)
				{
					Values values;
					for(int texel = 0; texel < 16; ++texel) values[texel] = texels[texel * 4 + channel];
					EncodeBc4(values, block + channel * 8);
				}
			}
		return blocks;
	}

	std::vector<std::uint8_t> DecompressBlocks(const std::uint8_t *blocks, int width, int height, BlockFormat format)
	{
		std::vector<std::uint8_t> rgba(static_cast<std::size_t>(std::max(width, 0)) * std::max(height, 0) * 4);
		if(!blocks || rgba.empty()) return rgba;
		if(format == BlockFormat::BC7) InitializeEncoder();
		const int blocksWide = (width + 3) / 4, blocksHigh = (height + 3) / 4;
		const std::size_t stride = BlockBytes(format);
		for(int blockY = 0; blockY < blocksHigh; ++blockY)
			for(int blockX = 0; blockX < blocksWide; ++blockX)
			{
				const std::uint8_t *block = blocks + (static_cast<std::size_t>(blockY) * blocksWide + blockX) * stride;
				std::uint8_t texels[64] = {};
				if(format == BlockFormat::BC7)
					basist::bc7u::unpack_bc7(block, reinterpret_cast<basist::color_rgba *>(texels));
				else
				{
					std::uint8_t values[16];
					for(int channel = 0; channel < (format == BlockFormat::BC5 ? 2 : 1); ++channel)
					{
						DecodeBc4(block + channel * 8, values);
						for(int texel = 0; texel < 16; ++texel) texels[texel * 4 + channel] = values[texel];
					}
					for(int texel = 0; texel < 16; ++texel) texels[texel * 4 + 3] = 255;
				}
				for(int y = 0; y < 4; ++y)
					for(int x = 0; x < 4; ++x)
					{
						const int targetX = blockX * 4 + x, targetY = blockY * 4 + y;
						if(targetX < width && targetY < height)
							std::memcpy(rgba.data() + (static_cast<std::size_t>(targetY) * width + targetX) * 4, texels + (y * 4 + x) * 4, 4);
					}
			}
		return rgba;
	}
}
}
