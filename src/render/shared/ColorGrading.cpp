#include "render/shared/ColorGrading.h"

#include "assets/textures/ImageDecode.h"
#include "core/diagnostics/Log.h"
#include "platform/FileSystem.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace Priston::Render
{
bool ColorGradingFromStrip(const std::uint8_t *rgba, int width, int height, ColorGradingTable *table)
{
    if(!rgba || !table || height < kMinColorGradingSize || height > kMaxColorGradingSize || width != height * height)
        return false;
    const int size = height;
    table->size = size;
    table->rgba.assign(static_cast<std::size_t>(size) * size * size * 4u, 0);
    for(int blue = 0; blue < size; ++blue)
        for(int green = 0; green < size; ++green)
            for(int red = 0; red < size; ++red)
            {
                const auto *source = rgba + (static_cast<std::size_t>(green) * width + blue * size + red) * 4u;
                auto *target = table->rgba.data() + ((static_cast<std::size_t>(blue) * size + green) * size + red) * 4u;
                std::copy(source, source + 3, target);
                target[3] = 255;
            }
    table->strength = 1.0f;
    return true;
}

ColorGradingTable LoadColorGradingStrip(const char *path)
{
    ColorGradingTable table;
    const std::string normalized = Priston::Platform::NormalizeAssetPath(path);
    std::error_code error;
    if(!std::filesystem::is_regular_file(std::filesystem::u8path(normalized), error))
        return table;
    DecodedImage image;
    if(!DecodeImageFile(normalized.c_str(), &image) ||
        !ColorGradingFromStrip(image.rgba.data(), image.width, image.height, &table))
    {
        Log::getInstance()->output(LOG_ERROR,
            "Colour grading strip %s is not a %d-%d texel strip (width = height squared); grading disabled",
            path, kMinColorGradingSize, kMaxColorGradingSize);
        return {};
    }
    return table;
}

void ApplyColorGrading(float rgb[3], const ColorGradingTable &table)
{
    if(!table.Valid())
        return;
    const int size = table.size;
    float coordinate[3];
    int lower[3], upper[3];
    float fraction[3];
    for(unsigned int channel = 0; channel < 3; ++channel)
    {
        // Same texel-centre mapping as the shader: c * (size - 1) / size + 0.5 / size.
        coordinate[channel] = std::clamp(rgb[channel], 0.0f, 1.0f) * static_cast<float>(size - 1);
        lower[channel] = std::min(static_cast<int>(std::floor(coordinate[channel])), size - 1);
        upper[channel] = std::min(lower[channel] + 1, size - 1);
        fraction[channel] = coordinate[channel] - static_cast<float>(lower[channel]);
    }
    const auto texel = [&](int red, int green, int blue, unsigned int channel) {
        return static_cast<float>(table.rgba[((static_cast<std::size_t>(blue) * size + green) * size + red) * 4u + channel]) /
            255.0f;
    };
    for(unsigned int channel = 0; channel < 3; ++channel)
    {
        float value = 0.0f;
        for(int corner = 0; corner < 8; ++corner)
        {
            const int red = corner & 1 ? upper[0] : lower[0];
            const int green = corner & 2 ? upper[1] : lower[1];
            const int blue = corner & 4 ? upper[2] : lower[2];
            const float weight = (corner & 1 ? fraction[0] : 1.0f - fraction[0]) *
                (corner & 2 ? fraction[1] : 1.0f - fraction[1]) * (corner & 4 ? fraction[2] : 1.0f - fraction[2]);
            value += texel(red, green, blue, channel) * weight;
        }
        rgb[channel] += (value - rgb[channel]) * table.strength;
    }
}
} // namespace Priston::Render
