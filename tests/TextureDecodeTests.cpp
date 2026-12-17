#include "assets/textures/ImageDecode.h"
#include "render/shared/TexturePixels.h"
#include <smLib3d/Library.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using namespace Priston::Render;

void Require(bool ok, const char *message)
{
    if (!ok)
        throw std::runtime_error(message);
}

struct Hash
{
    std::uint64_t value = 1469598103934665603ull;
    void Add(const void *data, std::size_t size)
    {
        const auto *bytes = static_cast<const unsigned char *>(data);
        for (std::size_t i = 0; i < size; ++i)
            value = (value ^ bytes[i]) * 1099511628211ull;
    }
    void Add(const DecodedImage &image)
    {
        const int header[3] = {image.width, image.height, image.hasAlpha ? 1 : 0};
        Add(header, sizeof(header));
        Add(image.rgba.data(), image.rgba.size());
    }
    void Add(const smLib3d::Image &image)
    {
        const std::uint32_t header[3] = {image.width, image.height, image.hasAlpha ? 1u : 0u};
        Add(header, sizeof(header));
        Add(image.rgba.data(), image.rgba.size());
    }
};

std::vector<std::filesystem::path> Textures(const std::filesystem::path &root)
{
    std::vector<std::filesystem::path> paths;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(root))
    {
        if (!entry.is_regular_file())
            continue;
        auto extension = entry.path().extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (extension == ".bmp" || extension == ".tga")
            paths.push_back(entry.path());
    }
    std::sort(paths.begin(), paths.end());
    return paths;
}

void Write(const std::filesystem::path &path, const std::vector<unsigned char> &bytes)
{
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    Require(file.good(), "cannot write a generated texture");
}

void Put32(std::vector<unsigned char> &bytes, std::size_t offset, std::uint32_t value)
{
    for (int i = 0; i < 4; ++i)
        bytes[offset + i] = static_cast<unsigned char>(value >> (8 * i));
}

// The formats the test assets lack, from fixed pseudo-random pixels: an 8-bit paletted BMP, a 16-bit TGA, a top-down
// 32-bit BMP with coverage, and odd sizes whose rows carry padding.
std::vector<std::filesystem::path> GeneratedTextures(const std::filesystem::path &directory)
{
    std::uint32_t state = 0x9e3779b9u;
    const auto next = [&state]() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    };
    std::vector<std::filesystem::path> paths;
    const auto bmp = [&](const char *name, int width, int height, int bpp, bool coverage) {
        const int palette = bpp == 8 ? 200 : 0;
        const std::size_t stride = (static_cast<std::size_t>(bpp) * width + 31) / 32 * 4;
        const std::size_t offset = 54 + static_cast<std::size_t>(palette) * 4;
        std::vector<unsigned char> bytes(offset + stride * height);
        bytes[0] = 'B';
        bytes[1] = 'M';
        Put32(bytes, 2, static_cast<std::uint32_t>(bytes.size()));
        Put32(bytes, 10, static_cast<std::uint32_t>(offset));
        Put32(bytes, 14, 40);
        Put32(bytes, 18, static_cast<std::uint32_t>(width));
        Put32(bytes, 22, static_cast<std::uint32_t>(coverage ? -height : height));
        bytes[26] = 1;
        bytes[28] = static_cast<unsigned char>(bpp);
        Put32(bytes, 46, static_cast<std::uint32_t>(palette));
        for (std::size_t i = 54; i < bytes.size(); ++i)
            bytes[i] = static_cast<unsigned char>(next());
        if (bpp == 8)
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x)
                    bytes[offset + y * stride + x] %= palette;
        paths.push_back(directory / name);
        Write(paths.back(), bytes);
    };
    const auto tga = [&](const char *name, int width, int height, int bpp, bool top) {
        std::vector<unsigned char> bytes(18 + static_cast<std::size_t>(width) * height * (bpp / 8));
        bytes[2] = 2;
        bytes[12] = static_cast<unsigned char>(width);
        bytes[13] = static_cast<unsigned char>(width >> 8);
        bytes[14] = static_cast<unsigned char>(height);
        bytes[15] = static_cast<unsigned char>(height >> 8);
        bytes[16] = static_cast<unsigned char>(bpp);
        bytes[17] = top ? 0x20 : 0;
        for (std::size_t i = 18; i < bytes.size(); ++i)
            bytes[i] = static_cast<unsigned char>(next());
        paths.push_back(directory / name);
        Write(paths.back(), bytes);
    };
    bmp("generated-palette.bmp", 37, 29, 8, false);
    bmp("generated-rgb.bmp", 61, 33, 24, false);
    bmp("generated-coverage.bmp", 45, 64, 32, true);
    bmp("generated-plain32.bmp", 64, 32, 32, false);
    tga("generated-555.tga", 50, 27, 16, false);
    tga("generated-rgb.tga", 33, 70, 24, true);
    tga("generated-rgba.tga", 128, 64, 32, false);
    return paths;
}

struct Totals
{
    Hash classic, coverage, assetSrgb, assetLinear, assetNormal;
    std::uint64_t pixels = 0;
    double decodeMs = 0, classicMipMs = 0, assetMipMs = 0;
};

double Since(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

// Each texture decoded as the world and the interface decode it, its classic mip chain, and the asset mip chain
// (sRGB colour, linear data and normal map) of every eighth texture.
Totals Run(const std::vector<std::filesystem::path> &paths)
{
    Totals totals;
    for (std::size_t index = 0; index < paths.size(); ++index)
    {
        const auto path = paths[index].string();
        DecodedImage image, coverage;
        auto start = std::chrono::steady_clock::now();
        const bool decoded = DecodeImageFile(path.c_str(), &image);
        const bool decodedCoverage = DecodeImageFile(path.c_str(), &coverage, BmpAlphaMode::UiCoverage);
        totals.decodeMs += Since(start);
        totals.classic.Add(&decoded, 1);
        totals.coverage.Add(&decodedCoverage, 1);
        if (decodedCoverage)
            totals.coverage.Add(coverage);
        if (!decoded)
            continue;
        totals.pixels += static_cast<std::uint64_t>(image.width) * image.height;
        std::vector<DecodedImage> levels;
        start = std::chrono::steady_clock::now();
        ForEachTextureMip(image, "", false, [](const char *, DecodedImage *) { return false; },
            [&](int, const DecodedImage &level) { levels.push_back(level); });
        totals.classicMipMs += Since(start);
        for (const auto &level : levels)
            totals.classic.Add(level);
        if (index % 8 != 0)
            continue;
        smLib3d::Image asset;
        asset.width = static_cast<std::uint32_t>(image.width);
        asset.height = static_cast<std::uint32_t>(image.height);
        asset.hasAlpha = image.hasAlpha;
        asset.rgba = image.rgba;
        start = std::chrono::steady_clock::now();
        const auto srgb = smLib3d::GenerateMipmaps(asset, smLib3d::ColorSpace::Srgb);
        const auto linear = smLib3d::GenerateMipmaps(asset, smLib3d::ColorSpace::Linear);
        const auto normal = smLib3d::GenerateMipmaps(asset, smLib3d::ColorSpace::Linear, true);
        totals.assetMipMs += Since(start);
        for (const auto &level : srgb)
            totals.assetSrgb.Add(level);
        for (const auto &level : linear)
            totals.assetLinear.Add(level);
        for (const auto &level : normal)
            totals.assetNormal.Add(level);
    }
    return totals;
}
} // namespace

// Decoding and mip generation are pinned to the bytes they gave before their per-format loops and kernels: any
// change to a decoded pixel, a mip texel or an image's alpha flag changes a hash.
int main(int argc, char **argv)
{
    try
    {
        Require(argc >= 2, "usage: PristonTextureDecodeTests <assets_test directory> [--benchmark]");
        const bool benchmark = argc >= 3 && std::strcmp(argv[2], "--benchmark") == 0;
        auto paths = Textures(argv[1]);
        const auto generatedDirectory = std::filesystem::current_path() / "texture-decode-generated";
        std::filesystem::create_directories(generatedDirectory);
        const auto generated = GeneratedTextures(generatedDirectory);
        paths.insert(paths.end(), generated.begin(), generated.end());
        Require(paths.size() > 1000, "the test textures are missing");
        const auto totals = Run(paths);
        std::filesystem::remove_all(generatedDirectory);
        std::printf("%zu textures, %llu pixels: classic %016llx coverage %016llx asset sRGB %016llx linear %016llx "
                    "normal %016llx\n",
            paths.size(), static_cast<unsigned long long>(totals.pixels),
            static_cast<unsigned long long>(totals.classic.value), static_cast<unsigned long long>(totals.coverage.value),
            static_cast<unsigned long long>(totals.assetSrgb.value), static_cast<unsigned long long>(totals.assetLinear.value),
            static_cast<unsigned long long>(totals.assetNormal.value));
        if (benchmark)
            std::printf("decode %.1f ms, classic mips %.1f ms, asset mips %.1f ms\n", totals.decodeMs,
                totals.classicMipMs, totals.assetMipMs);
        Require(totals.classic.value == 0x4f8ee670205e6b22ull && totals.coverage.value == 0xc2b2a1b646e6aafeull &&
                totals.assetSrgb.value == 0x24b4c6a53fa7a6a3ull && totals.assetLinear.value == 0x891bda38ec383b64ull &&
                totals.assetNormal.value == 0xa21a4ac312461fbcull,
            "decoded texture bytes changed");
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    std::puts("Texture decoding and mip chains give the recorded bytes.");
    return 0;
}
