#pragma once
#include "assets/textures/ImageDecode.h"
#include <string>
#include <utility>
#include <filesystem>
#include <smLib3d/Asset.h>
#include "render/materials/MaterialDescriptor.h"

#include "render/materials/EffectMaterials.h"
namespace Priston::Render
{
bool HasExtension(const char *path, const char *extension);
bool BuildMipPath(const char *basePath, int level, std::string *out);
void ApplyAlphaImage(DecodedImage *color, const DecodedImage &alpha);
// Packed straight RGBA8, distinct source/target vectors, filtered as stored (the classic textures' encoded values).
// Floor-halves each axis to at least one; odd dimensions use full-footprint area integration, even ones the truncated
// mean of each 2x2 block. Invalid/truncated images produce an empty target and zero dimensions; null output pointers
// are ignored.
void DownsampleRgba(const std::vector<unsigned char> &source, int width, int height, std::vector<unsigned char> *target,
                    int *targetWidth, int *targetHeight);
// Averaging thins an alpha-tested mask in every mip until distant foliage
// fades away. A mask (alpha mostly fully clear or fully opaque, both present)
// keeps in each level the base level's share of texels at or above the alpha
// test reference, by scaling the level's alpha up (Castano 2010).
inline constexpr int kClassicAlphaReference = 60;
inline constexpr int kAssetAlphaReference = 128;
struct AlphaCoverage
{
    bool mask = false;
    float coverage = 0.0f;
};
AlphaCoverage MeasureAlphaCoverage(const DecodedImage &image, int reference);
void PreserveAlphaCoverage(DecodedImage &level, const AlphaCoverage &base, int reference);
std::string LegacyTextureKey(const Priston::Render::TextureReference *texture);
bool DecodeUiOpacity(const char *path, const char *opacityPath, DecodedImage *color);
// New assets carry unbounded paths/embedded images and an explicit color space.
// The existing cache retains ownership and frame pins for both asset families.
std::string AssetTextureKey(const smLib3d::Texture &texture,
    const std::filesystem::path &directory, AssetTextureUsage usage);
bool DecodeAssetTexture(const smLib3d::Texture &texture,
    const std::filesystem::path &directory, AssetTextureUsage usage, std::vector<DecodedImage> &levels);

inline bool HasCompleteRgbaPixels(const DecodedImage& image)
{
    return image.width > 0 && image.height > 0 &&
        static_cast<size_t>(image.width) <= image.rgba.size() / 4 / static_cast<size_t>(image.height);
}

struct WorldTexturePolicy
{
    bool valid = false;
    bool authoredMips = false;
    bool rejectedOpacity = false;
};

// NameA bytes 0/1 are frozen sentinels, not paths. An external-mask request
// always excludes independent authored color mips, even if the mask is invalid
// or embedded alpha takes precedence. Both APIs use this same fallback policy.
template<class Load>
WorldTexturePolicy PrepareWorldTexture(DecodedImage& image, const char* opacityPath, Load&& load)
{
    if(!HasCompleteRgbaPixels(image)) return {};
    const bool external = opacityPath && static_cast<unsigned char>(opacityPath[0]) > 1;
    WorldTexturePolicy policy{true, !external, false};
    if(external && !image.hasAlpha)
    {
        DecodedImage mask;
        if(load(opacityPath, &mask) && HasCompleteRgbaPixels(mask) &&
            mask.width == image.width && mask.height == image.height)
            ApplyAlphaImage(&image, mask);
        else
            policy.rejectedOpacity = true;
    }
    return policy;
}

// The backend chooses the decoder and consumes each mip (GPU upload or staging).
// Only two CPU levels are kept here, including when authored mips are absent.
template <class Load, class Emit>
void ForEachTextureMip(const DecodedImage &image, const char *path, bool authored, Load &&load, Emit &&emit)
{
    if(!HasCompleteRgbaPixels(image))
        return;
    emit(0, image);
    const AlphaCoverage coverage = MeasureAlphaCoverage(image, kClassicAlphaReference);
    DecodedImage previous;
    const DecodedImage *current = &image;
    for (int level = 1; current->width != 1 || current->height != 1; ++level)
    {
        const int width = current->width > 1 ? current->width / 2 : 1;
        const int height = current->height > 1 ? current->height / 2 : 1;
        DecodedImage next;
        std::string mipPath;
        if (!authored || !BuildMipPath(path, level, &mipPath) || !load(mipPath.c_str(), &next) || next.width != width ||
            next.height != height || !HasCompleteRgbaPixels(next))
        {
            next.hasAlpha = image.hasAlpha;
            DownsampleRgba(current->rgba, current->width, current->height, &next.rgba, &next.width, &next.height);
            // Each level filters the unscaled one above it.
            if(coverage.mask)
            {
                DecodedImage preserved = next;
                PreserveAlphaCoverage(preserved, coverage, kClassicAlphaReference);
                emit(level, preserved);
                previous = std::move(next);
                current = &previous;
                continue;
            }
        }
        emit(level, next);
        previous = std::move(next);
        current = &previous;
    }
}
} // namespace Priston::Render
