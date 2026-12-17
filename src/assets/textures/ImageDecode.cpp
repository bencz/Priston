#include "assets/textures/ImageDecode.h"
#include "core/simd/SimdKernels.h"
#include "platform/FileSystem.h"
#include <smLib3d/Library.h>

#include <stdio.h>
#include <string.h>
#include <cstdint>
#include <limits>
#include <utility>
#include <exception>
#include <memory>

namespace Priston
{
namespace Render
{
	namespace
	{
		struct FileCloser
		{
			void operator()(FILE *file) const
			{
				fclose(file);
			}
		};

		template<class Path> bool ReadFileBytes(const Path &path, std::vector<unsigned char> &out)
		{
			std::unique_ptr<FILE, FileCloser> file(Platform::OpenFile(path, "rb"));
			if (!file || fseek(file.get(), 0, SEEK_END) != 0)
			{
				return false;
			}
			const long size = ftell(file.get());
			if (size <= 0 || static_cast<unsigned long long>(size) > 512ull * 1024 * 1024 || fseek(file.get(), 0, SEEK_SET) != 0)
			{
				return false;
			}
			out.resize(static_cast<size_t>(size));
			return fread(out.data(), 1, out.size(), file.get()) == out.size();
		}

		bool HasExtension(const char *path, const char *ext)
		{
			size_t lp = strlen(path), le = strlen(ext);
			if(lp < le)
				return false;
			const char *t = path + (lp - le);
			for(size_t i = 0; i < le; ++i)
			{
				char a = t[i], b = ext[i];
				if(a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
				if(b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
				if(a != b)
					return false;
			}
			return true;
		}

		// Priston obfuscates the file header of its .bmp ("A8") and .tga ("G8") assets by
		// ADDING i*i to each header byte; decrypt by subtracting it. Only the file header
		// is encrypted — the DIB/pixel data is plain. (Identical to the engine's 3D
		// texture loader, so UI assets decode the same way the world textures do.)
		void DecodeLegacyHeader(unsigned char *header, size_t size)
		{
			for(size_t i = 0; i < size; ++i)
				header[i] = (unsigned char)((header[i] - (i * i)) & 0xFF);
		}

		unsigned int U32(const unsigned char *p) { return (unsigned int)p[0] | ((unsigned int)p[1] << 8) | ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24); }
		unsigned int U16(const unsigned char *p) { return (unsigned int)p[0] | ((unsigned int)p[1] << 8); }

		bool DecodeBmp(const std::vector<unsigned char> &bytes, DecodedImage *out, BmpAlphaMode alphaMode)
		{
			if(bytes.size() < 54)
				return false;

			// The 14-byte BITMAPFILEHEADER, decrypted in-place when it is a legacy "A8".
			unsigned char fileHeader[14];
			memcpy(fileHeader, bytes.data(), 14);
			// Legacy "A8" assets: the file header is encrypted (the decrypted magic is
			// NOT "BM" — only bfOffBits matters, exactly like the engine's 3D loader).
			// Plain assets use "BM" or the legacy "C8" marker.
			bool legacy = fileHeader[0] == 'A' && fileHeader[1] == '8';
			if(legacy)
				DecodeLegacyHeader(fileHeader, 14);
			else if ((fileHeader[0] != 'B' || fileHeader[1] != 'M') && (fileHeader[0] != 'C' || fileHeader[1] != '8'))
			{
				return false;
			}

			unsigned int dataOffset = U32(fileHeader + 10);
			const unsigned char *info = bytes.data() + 14; // DIB header is plain
			unsigned int headerSize = U32(info + 0);
			int width = (int)U32(info + 4);
			int height = (int)U32(info + 8);
			unsigned int bpp = U16(info + 14);
			unsigned int compression = U32(info + 16);
			unsigned int clrUsed = U32(info + 32);
			// Some release A8 files leave bfOffBits zero. Their uncompressed
			// pixels follow the DIB and palette; never infer over a nonzero offset.
			if (legacy && dataOffset == 0)
			{
				const std::uint64_t paletteBytes = bpp == 8 ? 4ull * (clrUsed ? clrUsed : 256) : 0;
				const std::uint64_t inferred = 14ull + headerSize + paletteBytes;
				if (inferred > bytes.size() || inferred > std::numeric_limits<unsigned int>::max())
					return false;
				dataOffset = static_cast<unsigned int>(inferred);
			}
			if(headerSize < 40 || width <= 0 || height == 0 || compression != 0)
				return false;
			if(bpp != 8 && bpp != 24 && bpp != 32)
				return false;

			bool topDown = height < 0;
			if (height == std::numeric_limits<int>::min())
			{
				return false;
			}
			int h = topDown ? -height : height;
			int w = width;
			if (static_cast<std::uint64_t>(w) * h > 64ull * 1024 * 1024)
			{
				return false;
			}
			const std::uint64_t rowStride = ((static_cast<std::uint64_t>(bpp) * w + 31) / 32) * 4;
			if (14ull + headerSize > dataOffset || static_cast<std::uint64_t>(dataOffset) + rowStride * h > bytes.size())
			{
				return false;
			}

			// The palette as RGBA entries.
			unsigned char palette[256][4] = {};
			unsigned int paletteCount = 0;
			if(bpp == 8)
			{
				const std::uint64_t paletteOffset = 14ull + headerSize;
				paletteCount = clrUsed ? clrUsed : 256;
				if (paletteCount > 256 || paletteOffset + static_cast<std::uint64_t>(paletteCount) * 4 > dataOffset)
				{
					return false;
				}
				const unsigned char *entry = bytes.data() + paletteOffset;
				for (unsigned int index = 0; index < paletteCount; ++index, entry += 4)
				{
					palette[index][0] = entry[2];
					palette[index][1] = entry[1];
					palette[index][2] = entry[0];
					palette[index][3] = 255;
				}
			}

			out->width = w;
			out->height = h;
			// World BMPs keep their separate opacity-map contract. UI assets may carry
			// authored coverage in BI_RGB32; distinguish it from zeroed reserved bytes.
			out->hasAlpha = false;
			out->rgba.resize((size_t)w * h * 4);
			const bool readCoverage = bpp == 32 && alphaMode == BmpAlphaMode::UiCoverage;
			// The source alphas ANDed and ORed (bgraToRgba's result).
			std::uint32_t alphas = 0x00ffu;

			const auto &kernels = Priston::Simd::Active();
			for(int y = 0; y < h; ++y)
			{
				int srcY = topDown ? y : (h - 1 - y);
				const unsigned char *src = bytes.data() + dataOffset + (size_t)srcY * rowStride;
				unsigned char *dst = out->rgba.data() + (size_t)y * w * 4;
				if(bpp == 8)
				{
					for(int x = 0; x < w; ++x, dst += 4)
					{
						if (src[x] >= paletteCount)
						{
							return false;
						}
						memcpy(dst, palette[src[x]], 4);
					}
				}
				else if(bpp == 24)
				{
					kernels.bgrToRgba(src, dst, static_cast<std::size_t>(w));
				}
				else
				{
					const std::uint32_t row = kernels.bgraToRgba(src, dst, static_cast<std::size_t>(w), !readCoverage);
					alphas = (alphas & row & 0x00ffu) | ((alphas | row) & 0xff00u);
				}
			}
			const bool anyCoverage = (alphas & 0xff00u) != 0, anyTransparency = (alphas & 0x00ffu) != 0xffu;
			out->hasAlpha = readCoverage && anyCoverage && anyTransparency;
			if(readCoverage && !anyCoverage)
				for(size_t offset = 3; offset < out->rgba.size(); offset += 4)
					out->rgba[offset] = 255;
			return true;
		}

		bool DecodeTga(const std::vector<unsigned char> &bytes, DecodedImage *out)
		{
			if(bytes.size() < 18)
				return false;

			unsigned char header[18];
			memcpy(header, bytes.data(), 18);
			bool legacy = header[0] == 'G' && header[1] == '8';
			if(legacy)
				DecodeLegacyHeader(header, 18);

			unsigned int idLength = legacy ? 0u : header[0];
			unsigned int colorMapType = header[1];
			unsigned int imageType = header[2];
			int width = (int)((unsigned int)header[12] | ((unsigned int)header[13] << 8));
			int height = (int)((unsigned int)header[14] | ((unsigned int)header[15] << 8));
			unsigned int bpp = header[16];
			unsigned int descriptor = header[17];

			if(!legacy && (colorMapType != 0 || imageType != 2))
				return false;
			if (width <= 0 || height <= 0 || static_cast<std::uint64_t>(width) * height > 64ull * 1024 * 1024)
			{
				return false;
			}
			if(bpp != 16 && bpp != 24 && bpp != 32)
				return false;

			unsigned int bytesPP = bpp / 8;
			size_t srcOffset = 18 + idLength;
			size_t srcSize = (size_t)width * height * bytesPP;
			if(srcOffset + srcSize > bytes.size())
				return false;
			const unsigned char *pixels = bytes.data() + srcOffset;

			out->width = width;
			out->height = height;
			out->hasAlpha = (bpp == 32);
			out->rgba.resize((size_t)width * height * 4);

			bool topOrigin = (descriptor & 0x20) != 0; // bit5: origin top-left
			const auto &kernels = Priston::Simd::Active();
			for(int y = 0; y < height; ++y)
			{
				int srcY = topOrigin ? y : (height - 1 - y);
				const unsigned char *src = pixels + (size_t)srcY * width * bytesPP;
				unsigned char *dst = out->rgba.data() + (size_t)y * width * 4;
				if(bpp == 16)
				{
					for(int x = 0; x < width; ++x, src += 2, dst += 4)
					{
						unsigned short pixel = (unsigned short)(src[0] | (src[1] << 8));
						dst[0] = (unsigned char)(((pixel >> 10) & 0x1F) << 3);
						dst[1] = (unsigned char)(((pixel >> 5) & 0x1F) << 3);
						dst[2] = (unsigned char)((pixel & 0x1F) << 3);
						dst[3] = 255;
					}
				}
				else if(bpp == 24)
				{
					kernels.bgrToRgba(src, dst, static_cast<std::size_t>(width));
				}
				else
				{
					kernels.bgraToRgba(src, dst, static_cast<std::size_t>(width), false);
				}
			}
			return true;
		}
	}

	bool DecodeImageFile(const std::filesystem::path &path, smLib3d::Image *out)
	{
		if (!out) return false;
		try
		{
			std::vector<unsigned char> bytes;
			if (!ReadFileBytes(path, bytes)) return false;
			*out = smLib3d::DecodeImage(bytes);
			return true;
		}
		catch (const std::exception &)
		{
			return false;
		}
	}

	bool DecodeImageFile(const char *path, DecodedImage *out, BmpAlphaMode bmpAlpha)
	{
		if (!path || !out)
		{
			return false;
		}
		try
		{
			std::vector<unsigned char> bytes;
			if (!ReadFileBytes(path, bytes))
			{
				return false;
			}
			DecodedImage decoded;
			bool valid;
			const bool png = bytes.size() >= 8 &&
				memcmp(bytes.data(), "\x89PNG\r\n\x1a\n", 8) == 0;
			const bool jpeg = bytes.size() >= 3 && bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF;
			if (png || jpeg)
			{
				auto image = smLib3d::DecodeImage(bytes);
				decoded.width = static_cast<int>(image.width);
				decoded.height = static_cast<int>(image.height);
				decoded.hasAlpha = image.hasAlpha;
				decoded.rgba = std::move(image.rgba);
				valid = true;
			}
			else if (HasExtension(path, ".tga"))
			{
				valid = DecodeTga(bytes, &decoded) || DecodeBmp(bytes, &decoded, bmpAlpha);
			}
			else
			{
				valid = DecodeBmp(bytes, &decoded, bmpAlpha) || DecodeTga(bytes, &decoded);
			}
			if (!valid)
			{
				return false;
			}
			*out = std::move(decoded);
			return true;
		}
		catch (const std::exception &)
		{
			return false;
		}
	}
}
}
