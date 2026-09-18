#pragma once
#include "assets/textures/ImageDecode.h"
#include <string>
#include <utility>

#include "smLib3d/smd3d.h"
namespace Priston::Render
{
bool HasExtension(const char *path, const char *extension);
bool BuildMipPath(const char *basePath, int level, std::string *out);
void ApplyAlphaImage(DecodedImage *color, const DecodedImage &alpha);
void DownsampleRgba(const std::vector<unsigned char> &source, int width, int height, std::vector<unsigned char> *target,
                    int *targetWidth, int *targetHeight, bool srgb = false);
std::string LegacyTextureKey(const smTEXTUREHANDLE *texture);
bool DecodeUiOpacity(const char *path, const char *opacityPath, DecodedImage *color);

// The backend chooses the decoder and consumes each mip (GPU upload or staging).
// Only two CPU levels are kept here, including when authored mips are absent.
template <class Load, class Emit>
void ForEachTextureMip(const DecodedImage &image, const char *path, bool authored, bool srgb, Load &&load, Emit &&emit)
{
    emit(0, image);
    DecodedImage previous;
    const DecodedImage *current = &image;
    for (int level = 1; current->width != 1 || current->height != 1; ++level)
    {
        const int width = current->width > 1 ? current->width / 2 : 1;
        const int height = current->height > 1 ? current->height / 2 : 1;
        DecodedImage next;
        std::string mipPath;
        if (!authored || !BuildMipPath(path, level, &mipPath) || !load(mipPath.c_str(), &next) || next.width != width ||
            next.height != height)
        {
            next.hasAlpha = image.hasAlpha;
            DownsampleRgba(current->rgba, current->width, current->height, &next.rgba, &next.width, &next.height, srgb);
        }
        emit(level, next);
        previous = std::move(next);
        current = &previous;
    }
}
} // namespace Priston::Render
