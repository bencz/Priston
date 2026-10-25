#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace Priston::Render
{
// Colour grading table applied to the tone-mapped, sRGB-encoded image. Authored
// as a horizontal strip of size tiles of size x size pixels (width size*size,
// height size): within a tile red grows to the right and green downward; blue
// selects the tile. tools/make_color_grading_strip.py writes the identity strip
// to grade from.
struct ColorGradingTable
{
    int size = 0;
    // size^3 RGBA8 texels, red fastest, then green, then blue.
    std::vector<std::uint8_t> rgba;
    // Blend between the encoded image and its graded value; zero disables grading.
    float strength = 0.0f;

    bool Valid() const
    {
        return size >= 2 && rgba.size() == static_cast<std::size_t>(size) * size * size * 4u && strength > 0.0f;
    }
};

// Tables are 16 to 64 texels per axis.
inline constexpr int kMinColorGradingSize = 16;
inline constexpr int kMaxColorGradingSize = 64;
// The client looks for this strip relative to its working directory; without it
// the built-in look grades the image.
inline constexpr const char *kColorGradingStripPath = "image/ColorGrading.png";

// The built-in look (Etervale's default grade), applied to display-encoded
// colour: saturation and a split tone in linear light (shadows scaled toward
// blue, highlights offset toward warm white), then a smoothstep S-curve of each
// encoded channel blended by kBuiltInGradeContrast. Black stays black.
inline constexpr int kBuiltInGradeSize = kMaxColorGradingSize;
inline constexpr float kBuiltInGradeContrast = 0.12f;
inline constexpr float kBuiltInGradeSaturation = 1.06f;
inline constexpr float kBuiltInGradeSplitTone = 0.012f;
void BuiltInGradeColor(float rgb[3]);
ColorGradingTable BuiltInColorGrading();

// Converts a decoded strip; false (table unchanged) when the dimensions are not a
// supported strip.
bool ColorGradingFromStrip(const std::uint8_t *rgba, int width, int height, ColorGradingTable *table);
// Decodes a strip file (PNG, BMP or TGA). A missing file is not an error: the
// built-in look is returned. An unreadable strip disables grading.
ColorGradingTable LoadColorGradingStrip(const char *path);
// CPU mirror of Grade in filter.frag: trilinear lookup at texel centres of the
// encoded color, blended by strength. rgb is display-encoded in [0, 1].
void ApplyColorGrading(float rgb[3], const ColorGradingTable &table);
} // namespace Priston::Render
