#include "render/shared/TexturePixels.h"
#include "core/diagnostics/Log.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

namespace Priston::Render
{
bool HasExtension(const char *path, const char *extension)
{
    if (!path || !extension)
        return false;
    const char *dot = strrchr(path, '.');
    if (!dot)
        return false;
    while (*dot && *extension)
    {
        if (std::tolower(static_cast<unsigned char>(*dot++)) != std::tolower(static_cast<unsigned char>(*extension++)))
            return false;
    }
    return *dot == *extension;
}

bool BuildMipPath(const char *basePath, int level, std::string *out)
{
    if (!basePath || !out || level < 1 || level > 4)
        return false;
    const char *dot = strrchr(basePath, '.');
    if (!dot)
        return false;
    out->assign(basePath, (size_t)(dot - basePath));
    *out += "_mm";
    *out += (char)('0' + level);
    *out += dot;
    return true;
}

void ApplyAlphaImage(DecodedImage *color, const DecodedImage &alpha)
{
    if (!color || color->width != alpha.width || color->height != alpha.height)
        return;
    color->hasAlpha = true;
    size_t pixelCount = (size_t)color->width * (size_t)color->height;
    for (size_t i = 0; i < pixelCount; ++i)
    {
        size_t index = i * 4;
        color->rgba[index + 3] =
            (unsigned char)(((unsigned int)alpha.rgba[index + 0] + (unsigned int)alpha.rgba[index + 1] +
                             (unsigned int)alpha.rgba[index + 2]) /
                            3);
    }
}

void DownsampleRgba(const std::vector<unsigned char> &source, int sourceWidth, int sourceHeight,
                    std::vector<unsigned char> *target, int *targetWidth, int *targetHeight, bool srgb)
{
    *targetWidth = sourceWidth > 1 ? sourceWidth / 2 : 1;
    *targetHeight = sourceHeight > 1 ? sourceHeight / 2 : 1;
    target->assign((size_t)(*targetWidth) * (size_t)(*targetHeight) * 4, 0);

    for (int y = 0; y < *targetHeight; ++y)
    {
        for (int x = 0; x < *targetWidth; ++x)
        {
            unsigned int sum[4] = {};
            float linearSum[3] = {};
            unsigned int count = 0;
            int sourceX0 = x * 2;
            int sourceY0 = y * 2;
            int sourceX1 = sourceX0 + 2 < sourceWidth ? sourceX0 + 2 : sourceWidth;
            int sourceY1 = sourceY0 + 2 < sourceHeight ? sourceY0 + 2 : sourceHeight;
            for (int sourceY = sourceY0; sourceY < sourceY1; ++sourceY)
            {
                for (int sourceX = sourceX0; sourceX < sourceX1; ++sourceX)
                {
                    size_t sourceIndex = ((size_t)sourceY * (size_t)sourceWidth + (size_t)sourceX) * 4;
                    sum[0] += source[sourceIndex + 0];
                    sum[1] += source[sourceIndex + 1];
                    sum[2] += source[sourceIndex + 2];
                    sum[3] += source[sourceIndex + 3];
                    if (srgb)
                    {
                        for (int channel = 0; channel < 3; ++channel)
                        {
                            const float value = source[sourceIndex + channel] / 255.0f;
                            linearSum[channel] +=
                                value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
                        }
                    }
                    ++count;
                }
            }

            size_t targetIndex = ((size_t)y * (size_t)(*targetWidth) + (size_t)x) * 4;
            target->at(targetIndex + 0) = (unsigned char)(sum[0] / count);
            target->at(targetIndex + 1) = (unsigned char)(sum[1] / count);
            target->at(targetIndex + 2) = (unsigned char)(sum[2] / count);
            target->at(targetIndex + 3) = (unsigned char)(sum[3] / count);
            if (srgb)
            {
                for (int channel = 0; channel < 3; ++channel)
                {
                    const float linear = linearSum[channel] / count;
                    const float encoded =
                        linear <= 0.0031308f ? linear * 12.92f : 1.055f * std::pow(linear, 1.0f / 2.4f) - 0.055f;
                    target->at(targetIndex + channel) = static_cast<unsigned char>(std::round(encoded * 255.0f));
                }
            }
        }
    }
}

std::string LegacyTextureKey(const smTEXTUREHANDLE *texture)
{
    std::string key = texture && texture->Name[0] ? texture->Name : "";
    if (texture && (unsigned char)texture->NameA[0] > 1)
    {
        key += "|";
        key += texture->NameA;
    }
    return key;
}

bool DecodeUiOpacity(const char *path, const char *opacityPath, DecodedImage *color)
{
    if (!DecodeImageFile(path, color) || color->rgba.empty())
        return false;
    // A color TGA with embedded alpha takes precedence over the separate mask.
    if (color->hasAlpha)
        return true;
    DecodedImage opacity;
    if (!DecodeImageFile(opacityPath, &opacity) || opacity.rgba.empty() || color->width != opacity.width ||
        color->height != opacity.height)
        return false;
    ApplyAlphaImage(color, opacity);
    return true;
}
} // namespace Priston::Render
