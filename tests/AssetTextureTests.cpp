#include <smLib3d/Library.h>
#include "render/shared/TexturePixels.h"
#ifdef PRISTON_RENDER_D3D11
#include "render/backends/d3d11/D3D11TextureCache.h"
#include <wrl/client.h>
#else
#include "render/backends/opengl/OpenGLTextureCache.h"
#include <SDL.h>
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("Native texture reached legacy collision"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("Native texture reached legacy asset cache"); }
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { throw std::runtime_error("Native texture reached legacy message pump"); }
#endif

namespace
{
using namespace Priston::Render;
void Require(bool value, const char *message)
{
    if (!value)
        throw std::runtime_error(message);
}

struct Gpu
{
#ifdef PRISTON_RENDER_D3D11
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    D3D11TextureCache cache;
    using Handle = ID3D11ShaderResourceView *;
    bool Init()
    {
        return SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
            D3D11_SDK_VERSION, &device, nullptr, &context));
    }
    Handle Load(const smLib3d::Texture &texture, const std::filesystem::path &directory = {}, AssetTextureUsage usage = AssetTextureUsage::Source)
    {
        return cache.LoadAsset(device.Get(), context.Get(), texture, directory, usage, this);
    }
    std::vector<unsigned char> Read(Handle view, unsigned level, int width, int height, bool srgb)
    {
        Microsoft::WRL::ComPtr<ID3D11Resource> resource;
        view->GetResource(&resource);
        Microsoft::WRL::ComPtr<ID3D11Texture2D> source;
        Require(SUCCEEDED(resource.As(&source)), "Expected 2D texture");
        D3D11_TEXTURE2D_DESC desc{};
        source->GetDesc(&desc);
        Require(desc.Format == (srgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM),
            "Asset uploaded with wrong color space");
        Require(desc.MipLevels > level, "Mip chain incomplete");
        desc.Usage = D3D11_USAGE_STAGING;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc.BindFlags = 0;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> copy;
        Require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &copy)), "Cannot create readback texture");
        context->CopyResource(copy.Get(), source.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        Require(SUCCEEDED(context->Map(copy.Get(), level, D3D11_MAP_READ, 0, &mapped)), "Cannot map texture");
        std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 4);
        for (int row = 0; row < height; ++row)
            std::copy_n(static_cast<const unsigned char *>(mapped.pData) + row * mapped.RowPitch,
                width * 4, pixels.data() + row * width * 4);
        context->Unmap(copy.Get(), level);
        return pixels;
    }
#else
    SDL_Window *window = nullptr;
    SDL_GLContext context = nullptr;
    OpenGLTextureCache cache;
    using Handle = GLuint;
    bool Init()
    {
        SDL_SetMainReady();
        if (SDL_Init(SDL_INIT_VIDEO))
            return false;
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        window = SDL_CreateWindow("Asset texture test", 0, 0, 32, 32, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
        context = window ? SDL_GL_CreateContext(window) : nullptr;
        return context && InitializeOpenGLFunctions();
    }
    Handle Load(const smLib3d::Texture &texture, const std::filesystem::path &directory = {}, AssetTextureUsage usage = AssetTextureUsage::Source)
    {
        return cache.LoadAsset(nullptr, nullptr, texture, directory, usage, this);
    }
    std::vector<unsigned char> Read(Handle texture, unsigned level, int width, int height, bool srgb)
    {
        glBindTexture(GL_TEXTURE_2D, texture);
        GLint format = 0, actualWidth = 0, actualHeight = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D, level, GL_TEXTURE_INTERNAL_FORMAT, &format);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, level, GL_TEXTURE_WIDTH, &actualWidth);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, level, GL_TEXTURE_HEIGHT, &actualHeight);
        Require(format == (srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8), "Asset uploaded with wrong color space");
        Require(width == actualWidth && height == actualHeight, "Mip chain incomplete");
        std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 4);
        glGetTexImage(GL_TEXTURE_2D, level, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        Require(glGetError() == GL_NO_ERROR, "Texture readback emitted GL error");
        return pixels;
    }
#endif
    ~Gpu()
    {
        cache.Clear();
#ifndef PRISTON_RENDER_D3D11
        if (context) SDL_GL_DeleteContext(context);
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
#endif
    }
};

void Check(Gpu &gpu)
{
    smLib3d::Image image;
    image.width = image.height = 2;
    image.rgba = {0, 0, 0, 255, 255, 255, 255, 255, 0, 0, 0, 255, 255, 255, 255, 255};
    smLib3d::Texture texture;
    texture.encodedImage = smLib3d::EncodePng(image);
    const auto color = gpu.Load(texture);
    Require(color != Gpu::Handle{}, "sRGB embedded texture failed");
    Require(gpu.Read(color, 0, 2, 2, true) == image.rgba, "Base pixels changed during upload");
    auto mip = gpu.Read(color, 1, 1, 1, true);
    Require(mip[0] >= 187 && mip[0] <= 188 && mip[3] == 255, "sRGB mip was not filtered in linear light");
    const auto priston = gpu.Load(texture, {}, AssetTextureUsage::PristonColor);
    Require(priston != Gpu::Handle{} && priston != color, "Priston and PBR texture views collided");
    mip = gpu.Read(priston, 1, 1, 1, false);
    Require(mip[0] == 127, "Priston byte-domain mip rounding changed");
    texture.colorSpace = smLib3d::ColorSpace::Linear;
    const auto linear = gpu.Load(texture);
    Require(linear != Gpu::Handle{} && linear != color && linear != priston,
        "Linear, sRGB and Priston filtering cache identities collided");
    mip = gpu.Read(linear, 1, 1, 1, false);
    Require(mip[0] == 128, "Linear data mip changed");
    Require(gpu.Load(texture) == linear, "Asset texture cache miss for identical content");

    const auto directory = std::filesystem::temp_directory_path() /
        ("priston-textures-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    struct Cleanup
    {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
    } cleanup{directory};
    std::filesystem::create_directory(directory);
    {
        const auto write = [&](const char *name, const std::vector<std::uint8_t> &bytes) {
            std::ofstream file(directory / name, std::ios::binary);
            file.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
            Require(bool(file), "Cannot write authored mip fixture");
        };
        write("published.png", smLib3d::EncodePng(image));
        write("first_mm1.png", smLib3d::EncodePng({1, 1, {25, 50, 75, 255}, false}));
        write("second_mm1.png", smLib3d::EncodePng({1, 1, {75, 50, 25, 255}, false}));
        smLib3d::Texture authored;
        authored.path = "published.png";
        authored.sourcePath = "first.png";
        const auto first = gpu.Load(authored, directory, AssetTextureUsage::PristonColor);
        Require(first != Gpu::Handle{} && gpu.Read(first, 1, 1, 1, false)[0] == 127,
            "Native PNG loaded an obsolete split mip instead of filtering the full-resolution image");
        authored.sourcePath = "second.png";
        const auto second = gpu.Load(authored, directory, AssetTextureUsage::PristonColor);
        Require(second == first, "Obsolete source names prevented sharing an identical native mip chain");
        authored.sourceOpacityPath = "mask.bmp";
        const auto merged = gpu.Load(authored, directory, AssetTextureUsage::PristonColor);
        Require(merged == first, "An already merged opacity source changed the native texture identity");

        std::vector<std::uint8_t> tga(18, 0);
        tga[2] = 2; tga[12] = 2; tga[14] = 2; tga[16] = 24; tga[17] = 32;
        for (std::size_t i = 0; i < image.rgba.size(); i += 4)
            tga.insert(tga.end(), {image.rgba[i + 2], image.rgba[i + 1], image.rgba[i]});
        write("color.tga", tga);
        smLib3d::Texture masked;
        masked.path = "color.tga";
        masked.opacityPath = "missing.png";
        const auto missing = gpu.Load(masked, directory, AssetTextureUsage::PristonColor);
        Require(missing != Gpu::Handle{} && gpu.Read(missing, 0, 2, 2, false) == image.rgba,
            "Missing opacity discarded the base color image");
        masked.opacityPath = "first_mm1.png";
        const auto mismatched = gpu.Load(masked, directory, AssetTextureUsage::PristonColor);
        Require(mismatched != Gpu::Handle{} && gpu.Read(mismatched, 0, 2, 2, false) == image.rgba,
            "Invalid opacity dimensions discarded the base color image");
        masked.path = "published.png";
        masked.opacityPath = "missing.png";
        const auto embedded = gpu.Load(masked, directory, AssetTextureUsage::PristonColor);
        Require(embedded != Gpu::Handle{} && gpu.Read(embedded, 0, 2, 2, false) == image.rgba,
            "Missing unused opacity discarded embedded alpha");
    }
    {
        const smLib3d::Image cutout{1, 1, {12, 34, 56, 128}, true};
        const auto mask = smLib3d::EncodePng({2, 2, std::vector<std::uint8_t>(16, 255), false});
        {
            std::ofstream file(directory / "opacity.png", std::ios::binary);
            file.write(reinterpret_cast<const char *>(mask.data()), mask.size());
        }
        smLib3d::Texture coverage;
        coverage.encodedImage = smLib3d::EncodePng(cutout);
        coverage.opacityPath = "opacity.png";
        coverage.colorSpace = smLib3d::ColorSpace::Linear;
        const auto uploaded = gpu.Load(coverage, directory);
        Require(uploaded != Gpu::Handle{} && gpu.Read(uploaded, 0, 1, 1, false) == cutout.rgba,
            "Unused opacity dimensions rejected or changed embedded base coverage");
    }
    texture.path = std::string(90, 'x') + ".png";
    {
        std::ofstream file(directory / texture.path, std::ios::binary);
        file.write(reinterpret_cast<const char *>(texture.encodedImage.data()), texture.encodedImage.size());
    }
    texture.encodedImage.clear();
    const auto fromFile = gpu.Load(texture, directory);
    Require(fromFile != Gpu::Handle{} && gpu.Read(fromFile, 0, 2, 2, false) == image.rgba,
        "Long PNG path failed or was truncated");
    const std::string nestedName = u8"MixedCase/\u00c9p\u00e9e_\u65e5.png";
    std::filesystem::create_directory(directory / "MixedCase");
    {
        const auto bytes = smLib3d::EncodePng(image);
        std::ofstream file(directory / std::filesystem::u8path(nestedName), std::ios::binary);
        file.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    }
    texture.path = u8"mixedcase\\\u00c9p\u00e9e_\u65e5.PNG";
    const auto portableFile = gpu.Load(texture, directory);
    Require(portableFile != Gpu::Handle{} && gpu.Read(portableFile, 0, 2, 2, false) == image.rgba,
        "Native asset bypassed platform path resolution or lost its Unicode path");
    {
        struct RestoreDirectory
        {
            std::filesystem::path path = std::filesystem::current_path();
            ~RestoreDirectory() { std::filesystem::current_path(path); }
        } restore;
        std::filesystem::current_path(directory);
        std::filesystem::create_directory(directory / "models");
        Require(gpu.Load(texture, directory / "models") == portableFile,
            "Content-root texture reference was incorrectly prefixed with the model directory");
        texture.path = std::string(1, char(0xff)) + "old-drive/" + texture.path;
        Require(gpu.Load(texture, directory / "models") == portableFile,
            "Legacy authoring-directory bytes prevented resolving a valid texture suffix");
        texture.path = std::string(1, char(0xff)) + "missing.png";
        Require(gpu.Load(texture, directory / "models") == Gpu::Handle{},
            "Missing legacy reference bypassed normal texture-cache failure handling");
    }
    image.rgba = {255, 128, 128, 255, 128, 255, 128, 255, 255, 128, 128, 255, 128, 255, 128, 255};
    texture.path.clear();
    texture.encodedImage = smLib3d::EncodePng(image);
    texture.colorSpace = smLib3d::ColorSpace::Srgb; // Normal semantics must override this.
    const auto normal = gpu.Load(texture, {}, AssetTextureUsage::Normal);
    Require(normal != Gpu::Handle{}, "Normal texture upload failed");
    mip = gpu.Read(normal, 1, 1, 1, false);
    const double x = mip[0] / 127.5 - 1, y = mip[1] / 127.5 - 1, z = mip[2] / 127.5 - 1;
    Require(std::abs(x * x + y * y + z * z - 1) < 0.02 && x > 0.69 && y > 0.69,
        "Normal mip was not renormalized");
    auto pin = gpu.cache.Pin(normal);
    gpu.cache.ReleaseOwner(&gpu);
    Require(pin && gpu.cache.ResidentBytes() == 0, "Owner retirement did not preserve frame pin");
    Require(gpu.Read(normal, 1, 1, 1, false) == mip, "Pinned texture was destroyed before frame completion");
}

void CheckHq(Gpu &gpu, const std::filesystem::path &root)
{
    std::vector<std::filesystem::path> paths = {root / "glb/base_basic_pbr.glb",
        root / "animated/Meshy_AI_Frostfang_Orc_Shaman_Stand_Talking_Angry.glb"};
    const auto knight = root / "Solus_the_knight/Solus_the_knight.glb";
    if (std::filesystem::exists(knight)) paths.push_back(knight);
    const auto creature = root / "Mythcreature_round_4/Mythcreature_round_4.glb";
    if (std::filesystem::exists(creature)) paths.push_back(creature);
    for (const auto &path : paths)
    {
        std::ifstream file(path, std::ios::binary);
        Require(bool(file), "HQ texture fixture missing");
        const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        const auto asset = smLib3d::ImportGlb(bytes);
        for (const auto &material : asset.materials)
            for (const auto &binding : material.textures)
            {
                const bool normal = binding.semantic == smLib3d::TextureSemantic::Normal;
                const auto &texture = asset.textures[binding.texture];
                const auto handle = gpu.Load(texture, {}, normal ? AssetTextureUsage::Normal : AssetTextureUsage::Source);
                Require(handle != Gpu::Handle{}, "HQ GPU texture upload failed");
                const auto decoded = smLib3d::DecodeImage(texture.encodedImage);
                Require(gpu.Read(handle, 0, decoded.width, decoded.height,
                    !normal && texture.colorSpace == smLib3d::ColorSpace::Srgb) == decoded.rgba,
                    "HQ pixels changed on GPU upload/readback");
                gpu.cache.ReleaseOwner(&gpu);
            }
    }
}
}

int main(int argc, char **argv)
{
    try
    {
        Gpu gpu;
        if (!gpu.Init()) return 77;
        Check(gpu);
        if (argc == 2) CheckHq(gpu, argv[1]);
        return 0;
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
