#include "render/shared/TexturePixels.h"
#include "core/diagnostics/Log.h"
#include "platform/FileSystem.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <functional>
#include <smLib3d/Library.h>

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

AlphaCoverage MeasureAlphaCoverage(const DecodedImage &image, int reference)
{
    AlphaCoverage result;
    if(!image.hasAlpha || !HasCompleteRgbaPixels(image))
        return result;
    const std::size_t count = std::size_t(image.width) * image.height;
    std::size_t covered = 0, partial = 0;
    for(std::size_t texel = 0; texel < count; ++texel)
    {
        const int alpha = image.rgba[texel * 4 + 3];
        covered += alpha >= reference ? 1 : 0;
        partial += alpha >= 16 && alpha < 240 ? 1 : 0;
    }
    result.coverage = static_cast<float>(covered) / static_cast<float>(count);
    // Soft gradients (smoke, glows) are blended, not tested.
    result.mask = partial * 10 <= count * 3 && result.coverage > 0.02f && result.coverage < 0.98f;
    return result;
}

void PreserveAlphaCoverage(DecodedImage &level, const AlphaCoverage &base, int reference)
{
    if(!base.mask || !HasCompleteRgbaPixels(level))
        return;
    const std::size_t count = std::size_t(level.width) * level.height;
    // Even the smallest levels keep at least one covered texel.
    const std::size_t wanted = std::max<std::size_t>(1,
        static_cast<std::size_t>(std::lround(base.coverage * static_cast<float>(count))));
    std::vector<unsigned char> alphas(count);
    for(std::size_t texel = 0; texel < count; ++texel)
        alphas[texel] = level.rgba[texel * 4 + 3];
    // The alpha of the wanted-th most opaque texel must reach the reference.
    std::nth_element(alphas.begin(), alphas.begin() + (wanted - 1), alphas.end(), std::greater<unsigned char>());
    const int threshold = alphas[wanted - 1];
    if(threshold >= reference || threshold == 0)
        return;
    const float scale = std::min((static_cast<float>(reference) + 0.5f) / static_cast<float>(threshold), 8.0f);
    for(std::size_t texel = 0; texel < count; ++texel)
    {
        auto &alpha = level.rgba[texel * 4 + 3];
        alpha = static_cast<unsigned char>(std::min(255.0f, std::floor(static_cast<float>(alpha) * scale + 0.5f)));
    }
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
    if (!color || !HasCompleteRgbaPixels(*color) || !HasCompleteRgbaPixels(alpha) ||
        color->width != alpha.width || color->height != alpha.height)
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
    if(!target || !targetWidth || !targetHeight)
        return;
    if(sourceWidth <= 0 || sourceHeight <= 0 ||
        static_cast<size_t>(sourceWidth) > source.size() / 4 / static_cast<size_t>(sourceHeight))
    {
        target->clear();
        *targetWidth = *targetHeight = 0;
        return;
    }
    *targetWidth = sourceWidth > 1 ? sourceWidth / 2 : 1;
    *targetHeight = sourceHeight > 1 ? sourceHeight / 2 : 1;
    target->assign((size_t)(*targetWidth) * (size_t)(*targetHeight) * 4, 0);

    // For odd dimensions, a 2x2 kernel discards the last row/column and shifts
    // features at every mip. Integrate each destination footprint over the full
    // source extent. Integer overlap weights avoid seams/roundoff at boundaries.
    // Keep the common power-of-two path below byte-identical and inexpensive.
    if((sourceWidth > 1 && sourceWidth % 2) || (sourceHeight > 1 && sourceHeight % 2))
    {
        const std::int64_t width = *targetWidth, height = *targetHeight;
        for(std::int64_t y = 0; y < height; ++y)
        {
            const auto top = y * sourceHeight, bottom = (y + 1) * sourceHeight;
            for(std::int64_t x = 0; x < width; ++x)
            {
                const auto left = x * sourceWidth, right = (x + 1) * sourceWidth;
                std::uint64_t sum[4] = {}, totalWeight = 0;
                double linearSum[3] = {};
                for(auto sy = top / height; sy < (bottom + height - 1) / height; ++sy)
                {
                    const auto wy = std::min(bottom, (sy + 1) * height) - std::max(top, sy * height);
                    for(auto sx = left / width; sx < (right + width - 1) / width; ++sx)
                    {
                        const auto wx = std::min(right, (sx + 1) * width) - std::max(left, sx * width);
                        const auto weight = static_cast<std::uint64_t>(wx * wy);
                        const auto index = static_cast<size_t>(sy * sourceWidth + sx) * 4;
                        totalWeight += weight;
                        for(int channel = 0; channel < 4; ++channel)
                            sum[channel] += weight * source[index + channel];
                        if(srgb) for(int channel = 0; channel < 3; ++channel)
                        {
                            const double value = source[index + channel] / 255.0;
                            linearSum[channel] += weight * (value <= 0.04045 ? value / 12.92 :
                                std::pow((value + 0.055) / 1.055, 2.4));
                        }
                    }
                }
                const auto index = static_cast<size_t>(y * width + x) * 4;
                for(int channel = 0; channel < 4; ++channel)
                    (*target)[index + channel] = static_cast<unsigned char>(sum[channel] / totalWeight);
                if(srgb) for(int channel = 0; channel < 3; ++channel)
                {
                    const double linear = linearSum[channel] / totalWeight;
                    const double encoded = linear <= 0.0031308 ? linear * 12.92 :
                        1.055 * std::pow(linear, 1.0 / 2.4) - 0.055;
                    (*target)[index + channel] = static_cast<unsigned char>(
                        std::clamp(std::lround(encoded * 255.0), 0L, 255L));
                }
            }
        }
        return;
    }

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

std::string LegacyTextureKey(const Priston::Render::TextureReference *texture)
{
    std::string key = texture && texture->Name[0] ? texture->Name : "";
    if (texture && (unsigned char)texture->NameA[0] > 1)
    {
        key += "|";
        key += texture->NameA;
    }
    return key;
}

std::string AssetTextureKey(const smLib3d::Texture &texture,
    const std::filesystem::path &directory, AssetTextureUsage usage)
{
    std::string key = usage == AssetTextureUsage::PristonColor ? "asset-priston:" :
        usage == AssetTextureUsage::Normal ? "asset-normal:" :
        IsScalarUsage(usage) ? "asset-scalar" + std::to_string(ScalarUsageChannel(usage)) + ":" :
        texture.colorSpace == smLib3d::ColorSpace::Srgb ? "asset-srgb:" : "asset-linear:";
    const auto externalKey = [&](const std::string &reference) {
        const auto resolved = smLib3d::ResolveTexturePath(reference, directory, std::filesystem::current_path());
        if (!resolved.empty()) return std::filesystem::absolute(resolved).lexically_normal().u8string();
        // Preserve an identity for missing source references, including legacy
        // bytes that are not UTF-8. Decode failure uses the normal cache fallback.
        const auto base = std::filesystem::absolute(directory.empty() ? "." : directory).lexically_normal().u8string();
        return "missing:" + std::to_string(base.size()) + ":" + base + ":" + reference;
    };
    if (!texture.encodedImage.empty())
    {
        std::uint64_t digest = 14695981039346656037ull;
        for (const auto byte : texture.encodedImage)
            digest = (digest ^ byte) * 1099511628211ull;
        key += "embedded:" + std::to_string(texture.encodedImage.size()) + ":" + std::to_string(digest);
    }
    else
    {
        const auto path = externalKey(texture.path);
        key += std::to_string(path.size()) + ":" + path;
    }
    if (!texture.opacityPath.empty())
    {
        const auto path = externalKey(texture.opacityPath);
        key += ":" + std::to_string(path.size()) + ":" + path;
    }
    if (usage == AssetTextureUsage::PristonColor)
    {
        // Native assets derive their mip chain from the published full-resolution
        // image. Source names remain material identity metadata, not load paths.
        key += ":generated";
    }
    return key;
}

bool DecodeAssetTexture(const smLib3d::Texture &texture,
    const std::filesystem::path &directory, AssetTextureUsage usage, std::vector<DecodedImage> &levels)
{
    try
    {
        smLib3d::Image image;
        if (!texture.encodedImage.empty()) image = smLib3d::DecodeImage(texture.encodedImage);
        else if (!DecodeImageFile(smLib3d::ResolveTexturePath(texture.path, directory, std::filesystem::current_path()), &image))
            throw smLib3d::Error("Cannot decode asset texture: " + texture.path);
        if (usage == AssetTextureUsage::PristonColor)
        {
            DecodedImage color{static_cast<int>(image.width), static_cast<int>(image.height),
                image.hasAlpha, std::move(image.rgba)};
            const auto load = [&](const char *path, DecodedImage *out) {
                smLib3d::Image decoded;
                if (!DecodeImageFile(smLib3d::ResolveTexturePath(path, directory,
                    std::filesystem::current_path()), &decoded)) return false;
                *out = {static_cast<int>(decoded.width), static_cast<int>(decoded.height),
                    decoded.hasAlpha, std::move(decoded.rgba)};
                return true;
            };
            const auto policy = PrepareWorldTexture(color, texture.opacityPath.c_str(), false, load);
            if (policy.rejectedOpacity)
                Log::getInstance()->output(LOG_ERROR, "Asset opacity rejected; using color image: %s", texture.opacityPath.c_str());
            std::vector<DecodedImage> decoded;
            ForEachTextureMip(color, texture.path.c_str(), false, false, load,
                [&](int, const DecodedImage &level) { decoded.push_back(level); });
            levels = std::move(decoded);
            return policy.valid;
        }
        if (!texture.opacityPath.empty())
        {
            smLib3d::Image opacity;
            if (!DecodeImageFile(smLib3d::ResolveTexturePath(texture.opacityPath, directory, std::filesystem::current_path()), &opacity))
                throw smLib3d::Error("Cannot decode asset opacity: " + texture.opacityPath);
            smLib3d::MergeOpacity(image, opacity);
        }
        if (IsScalarUsage(usage))
        {
            const auto channel = ScalarUsageChannel(usage);
            for (std::size_t texel = 0; texel + 3 < image.rgba.size(); texel += 4)
            {
                const auto value = image.rgba[texel + channel];
                image.rgba[texel] = image.rgba[texel + 1] = image.rgba[texel + 2] = value;
                image.rgba[texel + 3] = 255;
            }
            image.hasAlpha = false;
        }
        auto mips = smLib3d::GenerateMipmaps(image,
            usage == AssetTextureUsage::Source ? texture.colorSpace : smLib3d::ColorSpace::Linear,
            usage == AssetTextureUsage::Normal);
        std::vector<DecodedImage> decoded;
        decoded.reserve(mips.size());
        AlphaCoverage coverage;
        for (auto &mip : mips)
        {
            DecodedImage level;
            level.width = static_cast<int>(mip.width);
            level.height = static_cast<int>(mip.height);
            level.hasAlpha = mip.hasAlpha;
            level.rgba = std::move(mip.rgba);
            // Coverage images are cut out by their material's alpha test.
            if (usage == AssetTextureUsage::Source && texture.alphaCoverage)
            {
                if (decoded.empty()) coverage = MeasureAlphaCoverage(level, kAssetAlphaReference);
                else PreserveAlphaCoverage(level, coverage, kAssetAlphaReference);
            }
            decoded.push_back(std::move(level));
        }
        levels = std::move(decoded);
        return true;
    }
    catch (const std::exception &error)
    {
        Log::getInstance()->output(LOG_ERROR, "Asset texture load failed: %s: %s", texture.path.c_str(), error.what());
        return false;
    }
}

bool DecodeUiOpacity(const char *path, const char *opacityPath, DecodedImage *color)
{
    if (!DecodeImageFile(path, color, BmpAlphaMode::UiCoverage) || color->rgba.empty())
        return false;
    // Embedded color-image coverage takes precedence over the separate mask.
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
