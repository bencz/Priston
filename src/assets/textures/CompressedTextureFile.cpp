#include "assets/textures/CompressedTextureFile.h"

#include <array>
#include <atomic>
#include <cstring>
#include <fstream>
#include <string>
#include <system_error>

namespace Priston
{
namespace Render
{
	namespace
	{
		constexpr std::uint32_t kDdsMagic = 0x20534444u;
		constexpr std::uint32_t kDx10FourCc = 0x30315844u;
		constexpr std::uint32_t kCacheMagic = 0x43425450u; // "PTBC"
		constexpr std::uint32_t kCacheVersion = 1;
		constexpr std::size_t kHeaderBytes = 4 + 124 + 20;
		constexpr std::uint32_t kDxgiBc4 = 80, kDxgiBc5 = 83, kDxgiBc7 = 98, kDxgiBc7Srgb = 99;
		constexpr std::uint32_t kDxgiRgba8 = 28, kDxgiRgba8Srgb = 29;

		void Put32(std::vector<std::uint8_t> &out, std::size_t offset, std::uint32_t value)
		{
			for(int byte = 0; byte < 4; ++byte) out[offset + byte] = static_cast<std::uint8_t>(value >> (8 * byte));
		}

		std::uint32_t Get32(const std::uint8_t *in, std::size_t offset)
		{
			std::uint32_t value = 0;
			for(int byte = 0; byte < 4; ++byte) value |= static_cast<std::uint32_t>(in[offset + byte]) << (8 * byte);
			return value;
		}

		std::uint32_t DxgiFormat(const EncodedTexture &texture)
		{
			if(!texture.compressed)
				return texture.srgb ? kDxgiRgba8Srgb : kDxgiRgba8;
			switch(texture.format)
			{
			case BlockFormat::BC4: return kDxgiBc4;
			case BlockFormat::BC5: return kDxgiBc5;
			default: return texture.srgb ? kDxgiBc7Srgb : kDxgiBc7;
			}
		}

		std::uint64_t Mix(std::uint64_t value)
		{
			value ^= value >> 33;
			value *= 0xff51afd7ed558ccdull;
			value ^= value >> 33;
			value *= 0xc4ceb9fe1a85ec53ull;
			return value ^ (value >> 33);
		}

		int ChainLength(int width, int height)
		{
			int levels = 1;
			while(width > 1 || height > 1)
			{
				width = width > 1 ? width / 2 : 1;
				height = height > 1 ? height / 2 : 1;
				++levels;
			}
			return levels;
		}
	}

	std::uint64_t HashBytes(const std::uint8_t *bytes, std::size_t size, std::uint64_t seed)
	{
		std::uint64_t hash = Mix(seed ^ (size * 0x9e3779b97f4a7c15ull));
		std::size_t offset = 0;
		for(; offset + 8 <= size; offset += 8)
		{
			std::uint64_t word = 0;
			std::memcpy(&word, bytes + offset, 8);
			hash = (hash ^ Mix(word)) * 0x100000001b3ull;
		}
		std::uint64_t tail = 0;
		for(std::size_t byte = 0; offset + byte < size; ++byte)
			tail |= static_cast<std::uint64_t>(bytes[offset + byte]) << (8 * byte);
		return Mix(hash ^ Mix(tail + size));
	}

	bool WriteCompressedTexture(const std::filesystem::path &path, const EncodedTexture &texture, std::uint64_t digest)
	{
		if(texture.levels.empty()) return false;
		const auto &base = texture.levels.front();
		std::vector<std::uint8_t> file(kHeaderBytes);
		Put32(file, 0, kDdsMagic);
		Put32(file, 4, 124);
		Put32(file, 8, 0x1u | 0x2u | 0x4u | 0x1000u | 0x20000u | 0x80000u);
		Put32(file, 12, static_cast<std::uint32_t>(base.height));
		Put32(file, 16, static_cast<std::uint32_t>(base.width));
		Put32(file, 20, static_cast<std::uint32_t>(base.bytes.size()));
		Put32(file, 28, static_cast<std::uint32_t>(texture.levels.size()));
		Put32(file, 32, kCacheMagic);
		Put32(file, 36, kCacheVersion);
		Put32(file, 40, static_cast<std::uint32_t>(digest));
		Put32(file, 44, static_cast<std::uint32_t>(digest >> 32));
		Put32(file, 76, 32);
		Put32(file, 80, 0x4u);
		Put32(file, 84, kDx10FourCc);
		Put32(file, 108, 0x1000u | 0x400000u | 0x8u);
		Put32(file, 128, DxgiFormat(texture));
		Put32(file, 132, 3);
		Put32(file, 140, 1);
		for(const auto &level : texture.levels)
			file.insert(file.end(), level.bytes.begin(), level.bytes.end());

		static std::atomic<std::uint64_t> sequence{0};
		std::error_code error;
		std::filesystem::create_directories(path.parent_path(), error);
		auto temporary = path;
		temporary += ".tmp" + std::to_string(sequence.fetch_add(1)) + "-" + std::to_string(digest);
		{
			std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
			if(!stream.write(reinterpret_cast<const char *>(file.data()), static_cast<std::streamsize>(file.size())))
			{
				stream.close();
				std::filesystem::remove(temporary, error);
				return false;
			}
		}
		std::filesystem::rename(temporary, path, error);
		if(error)
		{
			std::filesystem::remove(temporary, error);
			return std::filesystem::exists(path, error);
		}
		return true;
	}

	bool ReadCompressedTexture(const std::filesystem::path &path, std::uint64_t digest, EncodedTexture *texture)
	{
		if(!texture) return false;
		std::ifstream stream(path, std::ios::binary);
		if(!stream) return false;
		std::vector<std::uint8_t> file((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
		if(file.size() < kHeaderBytes || Get32(file.data(), 0) != kDdsMagic || Get32(file.data(), 4) != 124 ||
			Get32(file.data(), 84) != kDx10FourCc || Get32(file.data(), 32) != kCacheMagic ||
			Get32(file.data(), 36) != kCacheVersion || Get32(file.data(), 40) != static_cast<std::uint32_t>(digest) ||
			Get32(file.data(), 44) != static_cast<std::uint32_t>(digest >> 32) || Get32(file.data(), 132) != 3 ||
			Get32(file.data(), 140) != 1)
			return false;
		EncodedTexture result;
		result.compressed = true;
		switch(Get32(file.data(), 128))
		{
		case kDxgiBc4: result.format = BlockFormat::BC4; break;
		case kDxgiBc5: result.format = BlockFormat::BC5; break;
		case kDxgiBc7: result.format = BlockFormat::BC7; break;
		case kDxgiBc7Srgb: result.format = BlockFormat::BC7; result.srgb = true; break;
		case kDxgiRgba8: result.compressed = false; break;
		case kDxgiRgba8Srgb: result.compressed = false; result.srgb = true; break;
		default: return false;
		}
		int width = static_cast<int>(Get32(file.data(), 16)), height = static_cast<int>(Get32(file.data(), 12));
		const auto levels = Get32(file.data(), 28);
		// Block chains run to 1x1; an RGBA8 chain may stop sooner, as its source's mips did.
		if(width <= 0 || height <= 0 || width > 16384 || height > 16384 || levels == 0 ||
			levels > static_cast<std::uint32_t>(ChainLength(width, height)) ||
			(result.compressed && levels != static_cast<std::uint32_t>(ChainLength(width, height))))
			return false;
		std::size_t offset = kHeaderBytes;
		for(std::uint32_t level = 0; level < levels; ++level)
		{
			const auto bytes = result.compressed ? BlockLevelBytes(result.format, width, height) :
				static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u;
			if(file.size() - offset < bytes) return false;
			result.levels.push_back({width, height, std::vector<std::uint8_t>(file.begin() + static_cast<std::ptrdiff_t>(offset),
				file.begin() + static_cast<std::ptrdiff_t>(offset + bytes))});
			offset += bytes;
			width = width > 1 ? width / 2 : 1;
			height = height > 1 ? height / 2 : 1;
		}
		if(offset != file.size()) return false;
		*texture = std::move(result);
		return true;
	}
}
}
