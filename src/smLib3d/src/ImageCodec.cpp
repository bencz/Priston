#include <smLib3d/Library.h>
#include "ImageCodecBackend.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace smLib3d
{
namespace
{
std::uint32_t Read32(const std::vector<std::uint8_t> &bytes, std::size_t offset)
{
	if (offset > bytes.size() || 4 > bytes.size() - offset)
	{
		throw Error("Truncated texture header");
	}
	return bytes[offset] | (std::uint32_t(bytes[offset + 1]) << 8) | (std::uint32_t(bytes[offset + 2]) << 16) | (std::uint32_t(bytes[offset + 3]) << 24);
}

void Write32(std::vector<std::uint8_t> &bytes, std::size_t offset, std::uint32_t value)
{
	for (std::size_t i = 0; i < 4; ++i)
	{
		bytes.at(offset + i) = static_cast<std::uint8_t>(value >> (i * 8));
	}
}

void CheckImage(const Image &image)
{
	const std::uint64_t pixels = std::uint64_t(image.width) * image.height;
	if (image.width == 0 || image.height == 0 || pixels > std::numeric_limits<int>::max() / 4 || image.rgba.size() != pixels * 4)
	{
		throw Error("Invalid RGBA8 image dimensions or pixel stream");
	}
}

double ToLinear(double value)
{
	if (value <= 0.04045)
	{
		return value / 12.92;
	}
	return std::pow((value + 0.055) / 1.055, 2.4);
}

double ToSrgb(double value)
{
	if (value <= 0.0031308)
	{
		return value * 12.92;
	}
	return 1.055 * std::pow(value, 1 / 2.4) - 0.055;
}
}

Image DecodeImage(const std::vector<std::uint8_t> &bytes, const Limits &limits)
{
	if (bytes.size() < 18 || bytes.size() > limits.fileBytes || bytes.size() > std::numeric_limits<int>::max())
	{
		throw Error("Texture file is truncated or exceeds the decoder budget");
	}
	std::vector<std::uint8_t> decodedHeader;
	const std::uint8_t *data = bytes.data();
	const bool a8 = bytes[0] == 'A' && bytes[1] == '8';
	const bool c8 = bytes[0] == 'C' && bytes[1] == '8';
	const bool g8 = bytes[0] == 'G' && bytes[1] == '8';
	const bool bmp = a8 || c8 || (bytes[0] == 'B' && bytes[1] == 'M');
	if (a8 || c8 || g8)
	{
		decodedHeader = bytes;
		if (a8 || g8)
		{
			const std::size_t count = a8 ? 14 : 18;
			for (std::size_t i = 0; i < count; ++i)
			{
				decodedHeader[i] = static_cast<std::uint8_t>(decodedHeader[i] - i * i);
			}
		}
		if (g8)
		{
			decodedHeader[0] = 0;
			decodedHeader[1] = 0;
			decodedHeader[2] = 2;
		}
		else
		{
			decodedHeader[0] = 'B';
			decodedHeader[1] = 'M';
			if (Read32(decodedHeader, 10) == 0)
			{
				const auto dibSize = Read32(decodedHeader, 14);
				const auto bpp = Read32(decodedHeader, 26) >> 16;
				const auto palette = Read32(decodedHeader, 46);
				const std::uint64_t paletteBytes = bpp == 8 ? 4ull * (palette == 0 ? 256 : palette) : 0;
				const auto offset = 14ull + dibSize + paletteBytes;
				if (offset > decodedHeader.size())
				{
					throw Error("Invalid A8 bitmap offset");
				}
				Write32(decodedHeader, 10, static_cast<std::uint32_t>(offset));
			}
		}
		data = decodedHeader.data();
	}
	int width = 0;
	int height = 0;
	int components = 0;
	const int length = static_cast<int>(bytes.size());
	if (!detail::imageCodec::Inspect(data, length, &width, &height, &components) || width <= 0 || height <= 0)
	{
		throw Error("Unsupported or invalid texture header");
	}
	const std::uint64_t pixels = std::uint64_t(width) * height;
	if (pixels > limits.imagePixels || pixels > limits.allocationBytes / 8)
	{
		throw Error("Decoded texture exceeds pixel or allocation budget");
	}
	if (detail::imageCodec::Is16Bit(data, length))
	{
		throw Error("RGBA8 migration refuses to truncate a 16-bit texture");
	}
	using Pixels = std::unique_ptr<std::uint8_t, decltype(&detail::imageCodec::Free)>;
	Pixels rgba(detail::imageCodec::Decode(data, length, &width, &height, &components), detail::imageCodec::Free);
	if (!rgba)
	{
		throw Error("Texture pixel decoding failed");
	}
	Image image;
	image.width = static_cast<std::uint32_t>(width);
	image.height = static_cast<std::uint32_t>(height);
	image.hasAlpha = !bmp && (components == 2 || components == 4);
	image.rgba.assign(rgba.get(), rgba.get() + pixels * 4);
	if (bmp)
	{
		// Source BMP alpha bytes were ignored; transparency was a separate map.
		for (std::size_t i = 3; i < image.rgba.size(); i += 4)
		{
			image.rgba[i] = 255;
		}
	}
	return image;
}

void MergeOpacity(Image &image, const Image &opacity)
{
	CheckImage(image);
	CheckImage(opacity);
	const bool hasCoverage = [&image]
	{
		for (std::size_t i = 3; i < image.rgba.size(); i += 4)
		{
			if (image.rgba[i] != 255)
				return true;
		}
		return false;
	}();
	if (!hasCoverage)
	{
		if (image.width != opacity.width || image.height != opacity.height)
		{
			throw Error("Opacity dimensions differ from the base texture");
		}
		for (std::size_t i = 0; i < image.rgba.size(); i += 4)
		{
			image.rgba[i + 3] = static_cast<std::uint8_t>((std::uint32_t(opacity.rgba[i]) + opacity.rgba[i + 1] + opacity.rgba[i + 2]) / 3);
		}
	}
	image.hasAlpha = true;
}

std::vector<std::uint8_t> EncodePng(const Image &image)
{
	CheckImage(image);
	int size = 0;
	using Bytes = std::unique_ptr<unsigned char, decltype(&std::free)>;
	Bytes bytes(detail::imageCodec::Encode(image.rgba.data(), static_cast<int>(image.width * 4), static_cast<int>(image.width), static_cast<int>(image.height), &size), std::free);
	if (!bytes || size <= 0)
	{
		throw Error("PNG encoding failed");
	}
	return {bytes.get(), bytes.get() + size};
}

std::vector<std::uint8_t> EncodeJpeg(const Image &image, int quality)
{
    CheckImage(image);
    if (quality < 1 || quality > 100 || image.width > 65535 || image.height > 65535)
    {
        throw Error("Invalid JPEG dimensions or quality");
    }
    struct Output
    {
        std::vector<std::uint8_t> bytes;
        bool failed = false;
    } output;
    const auto write = [](void *context, void *data, int size)
    {
        auto &destination = *static_cast<Output *>(context);
        if (destination.failed || size <= 0)
        {
            return;
        }
        // Never unwind an allocation failure through the third-party callback.
        try
        {
            const auto *first = static_cast<const std::uint8_t *>(data);
            destination.bytes.insert(destination.bytes.end(), first, first + size);
        }
        catch (...)
        {
            destination.failed = true;
        }
    };
    if (!detail::imageCodec::EncodeJpeg(image.rgba.data(), static_cast<int>(image.width),
        static_cast<int>(image.height), quality, write, &output) || output.failed || output.bytes.empty())
    {
        throw Error("JPEG encoding failed");
    }
    return std::move(output.bytes);
}

std::vector<Image> GenerateMipmaps(const Image &image, ColorSpace colorSpace, bool normalMap)
{
	CheckImage(image);
	// Each byte as the filter reads it, the same doubles the per-sample conversion gives: alpha and data as value / 255,
	// sRGB colour in linear light, a normal's component in [-1, 1].
	double alphas[256], values[256];
	for (int byte = 0; byte < 256; ++byte)
	{
		alphas[byte] = byte / 255.0;
		double value = byte / 255.0;
		if (normalMap)
		{
			value = value * 2 - 1;
		}
		else if (colorSpace == ColorSpace::Srgb)
		{
			value = ToLinear(value);
		}
		values[byte] = value;
	}
	std::vector<Image> levels;
	levels.push_back(image);
	while (levels.back().width > 1 || levels.back().height > 1)
	{
		const auto &source = levels.back();
		Image target;
		target.hasAlpha = source.hasAlpha;
		target.width = std::max(1u, source.width / 2);
		target.height = std::max(1u, source.height / 2);
		target.rgba.resize(std::size_t(target.width) * target.height * 4);
		for (std::uint32_t y = 0; y < target.height; ++y)
		{
			for (std::uint32_t x = 0; x < target.width; ++x)
			{
				double sum[4] = {};
				double samples = 0;
				const auto x0 = std::uint64_t(x) * source.width / target.width;
				const auto x1 = std::uint64_t(x + 1) * source.width / target.width;
				const auto y0 = std::uint64_t(y) * source.height / target.height;
				const auto y1 = std::uint64_t(y + 1) * source.height / target.height;
				for (auto sy = y0; sy < y1; ++sy)
				{
					for (auto sx = x0; sx < x1; ++sx)
					{
						const auto offset = (sy * source.width + sx) * 4;
						const double alpha = alphas[source.rgba[offset + 3]];
						for (std::size_t channel = 0; channel < 3; ++channel)
						{
							double value = values[source.rgba[offset + channel]];
							if (!normalMap)
							{
								value *= alpha;
							}
							sum[channel] += value;
						}
						sum[3] += alpha;
						++samples;
					}
				}
				if (normalMap)
				{
					const Vec3 normal = Normalize(Vec3{sum[0], sum[1], sum[2]});
					sum[0] = normal.x * 0.5 + 0.5;
					sum[1] = normal.y * 0.5 + 0.5;
					sum[2] = normal.z * 0.5 + 0.5;
				}
				else
				{
					for (std::size_t channel = 0; channel < 3; ++channel)
					{
						sum[channel] = sum[3] > 0 ? sum[channel] / sum[3] : 0;
						if (colorSpace == ColorSpace::Srgb)
						{
							sum[channel] = ToSrgb(sum[channel]);
						}
					}
				}
				sum[3] /= samples;
				for (std::size_t channel = 0; channel < 4; ++channel)
				{
					target.rgba[(std::size_t(y) * target.width + x) * 4 + channel] = static_cast<std::uint8_t>(std::clamp(std::round(sum[channel] * 255), 0.0, 255.0));
				}
			}
		}
		levels.push_back(std::move(target));
	}
	return levels;
}
}
