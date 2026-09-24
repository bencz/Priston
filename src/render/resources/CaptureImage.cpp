#include "render/resources/CaptureImage.h"

#include "platform/Platform.h"
#include <smLib3d/Library.h>

#include <array>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <limits>

namespace
{
constexpr std::array<std::array<std::uint8_t, 7>, 11> Glyphs = {{
    {{0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}}, // 0
    {{0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}}, // 1
    {{0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}}, // 2
    {{0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}}, // 3
    {{0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}}, // 4
    {{0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E}}, // 5
    {{0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E}}, // 6
    {{0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}}, // 7
    {{0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}}, // 8
    {{0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E}}, // 9
    {{0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}}  // -
}};

std::size_t RowStride(int width)
{
    return (static_cast<std::size_t>(width) * 3u + 3u) & ~std::size_t(3u);
}

void WriteU16(std::ostream& output, std::uint16_t value)
{
    const char bytes[2] = {
        static_cast<char>(value & 0xFFu),
        static_cast<char>((value >> 8u) & 0xFFu)};
    output.write(bytes, sizeof(bytes));
}

void WriteU32(std::ostream& output, std::uint32_t value)
{
    const char bytes[4] = {
        static_cast<char>(value & 0xFFu),
        static_cast<char>((value >> 8u) & 0xFFu),
        static_cast<char>((value >> 16u) & 0xFFu),
        static_cast<char>((value >> 24u) & 0xFFu)};
    output.write(bytes, sizeof(bytes));
}

bool SaveBmp(const std::string& path, int width, int height,
             const std::vector<std::uint8_t>& bgr)
{
    const std::size_t stride = RowStride(width);
    const std::size_t imageBytes = stride * static_cast<std::size_t>(height);
    if (imageBytes > std::numeric_limits<std::uint32_t>::max() - 54u)
        return false;

    std::ofstream output(Priston::Platform::NormalizeAssetPath(path.c_str()),
                         std::ios::binary | std::ios::trunc);
    if (!output)
        return false;

    WriteU16(output, 0x4D42u);
    WriteU32(output, static_cast<std::uint32_t>(54u + imageBytes));
    WriteU16(output, 0u);
    WriteU16(output, 0u);
    WriteU32(output, 54u);

    WriteU32(output, 40u);
    WriteU32(output, static_cast<std::uint32_t>(width));
    WriteU32(output, static_cast<std::uint32_t>(height));
    WriteU16(output, 1u);
    WriteU16(output, 24u);
    WriteU32(output, 0u);
    WriteU32(output, static_cast<std::uint32_t>(imageBytes));
    WriteU32(output, 0u);
    WriteU32(output, 0u);
    WriteU32(output, 0u);
    WriteU32(output, 0u);

    for (int y = height - 1; y >= 0; --y)
    {
        output.write(reinterpret_cast<const char*>(bgr.data() + stride * static_cast<std::size_t>(y)),
                     static_cast<std::streamsize>(stride));
    }
    return output.good();
}
}

namespace Priston
{
namespace Render
{
namespace Capture
{
bool Save(const std::string& path, int width, int height,
          const std::vector<std::uint8_t>& bgr, bool jpeg)
{
    if (width <= 0 || height <= 0 ||
        bgr.size() < RowStride(width) * static_cast<std::size_t>(height))
        return false;

    if (!jpeg)
        return SaveBmp(path, width, height, bgr);

    try
    {
        const std::uint64_t pixels = static_cast<std::uint64_t>(width) * height;
        if (width > 65535 || height > 65535 || pixels > 64ull * 1024 * 1024)
        {
            return false;
        }
        smLib3d::Image image;
        image.width = static_cast<std::uint32_t>(width);
        image.height = static_cast<std::uint32_t>(height);
        image.rgba.resize(static_cast<std::size_t>(pixels) * 4);
        for (int y = 0; y < height; ++y)
        {
            const auto *source = bgr.data() + RowStride(width) * y;
            auto *destination = image.rgba.data() + static_cast<std::size_t>(width) * y * 4;
            for (int x = 0; x < width; ++x)
            {
                destination[x * 4] = source[x * 3 + 2];
                destination[x * 4 + 1] = source[x * 3 + 1];
                destination[x * 4 + 2] = source[x * 3];
                destination[x * 4 + 3] = 255;
            }
        }
        const auto bytes = smLib3d::EncodeJpeg(image);
        std::ofstream output(Platform::NormalizeAssetPath(path.c_str()), std::ios::binary | std::ios::trunc);
        output.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        output.close();
        return !output.fail();
    }
    catch (const std::exception &)
    {
        return false;
    }
}

void DrawTimestamp(std::vector<std::uint8_t>& bgr, int width, int height,
                   const std::string& timestamp)
{
    constexpr int originX = 10;
    constexpr int originY = 30;
    constexpr int scale = 2;
    const std::size_t stride = RowStride(width);
    int cursorX = originX;

    for (char character : timestamp)
    {
        const int glyphIndex = character >= '0' && character <= '9'
            ? character - '0'
            : character == '-' ? 10 : -1;
        if (glyphIndex >= 0)
        {
            for (int row = 0; row < 7; ++row)
            {
                for (int column = 0; column < 5; ++column)
                {
                    if ((Glyphs[static_cast<std::size_t>(glyphIndex)][static_cast<std::size_t>(row)] &
                         (1u << (4 - column))) == 0)
                        continue;
                    for (int dy = 0; dy < scale; ++dy)
                    {
                        for (int dx = 0; dx < scale; ++dx)
                        {
                            const int x = cursorX + column * scale + dx;
                            const int y = originY + row * scale + dy;
                            if (x < 0 || x >= width || y < 0 || y >= height)
                                continue;
                            std::uint8_t* pixel = bgr.data() + stride * static_cast<std::size_t>(y) +
                                                  static_cast<std::size_t>(x) * 3u;
                            pixel[0] = pixel[1] = pixel[2] = 255u;
                        }
                    }
                }
            }
        }
        cursorX += 6 * scale;
    }
}

std::string Timestamp(bool)
{
    const std::time_t now = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::now());
    std::tm local = {};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char buffer[64] = {};
    std::snprintf(buffer, sizeof(buffer), "%d-%d-%d-%d-%d-%d",
                  local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                  local.tm_hour, local.tm_min, local.tm_sec);
    return buffer;
}
}
}
}
