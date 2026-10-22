#include <smLib3d/Library.h>
#include "assets/textures/BlockCompression.h"
#include "render/shared/AssetTexturePreparation.h"
#include "render/shared/TexturePixels.h"
#ifdef PRISTON_RENDER_D3D11
#include "render/backends/d3d11/D3D11TextureCache.h"
#include <wrl/client.h>
#elif defined(PRISTON_RENDER_VULKAN)
#include "render/backends/vulkan/VulkanTextureCache.h"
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
#include <thread>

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
    Handle Request(const smLib3d::Texture &texture, const std::filesystem::path &directory, AssetTextureUsage usage,
        std::shared_ptr<const D3D11TextureCache::AssetTicket> *pending)
    {
        return cache.LoadAsset(device.Get(), context.Get(), texture, directory, usage, this, pending);
    }
    void Finish() { cache.FinishPreparedTextures(device.Get()); }
    void UploadPrepared() { cache.UploadPreparedTextures(device.Get(), std::chrono::seconds(10)); }
    std::string Format(Handle view)
    {
        Microsoft::WRL::ComPtr<ID3D11Resource> resource;
        view->GetResource(&resource);
        Microsoft::WRL::ComPtr<ID3D11Texture2D> source;
        Require(SUCCEEDED(resource.As(&source)), "Expected 2D texture");
        D3D11_TEXTURE2D_DESC desc{};
        source->GetDesc(&desc);
        switch (desc.Format)
        {
        case DXGI_FORMAT_R8G8B8A8_UNORM: return "rgba8";
        case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: return "srgb8";
        case DXGI_FORMAT_BC4_UNORM: return "bc4";
        case DXGI_FORMAT_BC5_UNORM: return "bc5";
        case DXGI_FORMAT_BC7_UNORM: return "bc7";
        case DXGI_FORMAT_BC7_UNORM_SRGB: return "bc7srgb";
        default: return "other";
        }
    }
    // Raw level bytes: block rows of a compressed texture.
    std::vector<unsigned char> Raw(Handle view, unsigned level, std::size_t rowBytes, int rows)
    {
        Microsoft::WRL::ComPtr<ID3D11Resource> resource;
        view->GetResource(&resource);
        Microsoft::WRL::ComPtr<ID3D11Texture2D> source;
        Require(SUCCEEDED(resource.As(&source)), "Expected 2D texture");
        D3D11_TEXTURE2D_DESC desc{};
        source->GetDesc(&desc);
        Require(desc.MipLevels > level, "Mip chain incomplete");
        desc.Usage = D3D11_USAGE_STAGING;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc.BindFlags = 0;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> copy;
        Require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &copy)), "Cannot create readback texture");
        context->CopyResource(copy.Get(), source.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        Require(SUCCEEDED(context->Map(copy.Get(), level, D3D11_MAP_READ, 0, &mapped)), "Cannot map texture");
        std::vector<unsigned char> bytes(rowBytes * rows);
        for (int row = 0; row < rows; ++row)
            std::copy_n(static_cast<const unsigned char *>(mapped.pData) + row * mapped.RowPitch, rowBytes,
                bytes.data() + row * rowBytes);
        context->Unmap(copy.Get(), level);
        return bytes;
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
#elif defined(PRISTON_RENDER_VULKAN)
    Vulkan::Device device;
    VulkanTextureCache cache;
    using Handle = Vulkan::Image *;
    bool Init() { return device.Initialize(nullptr, 1, 1, false, true); }
    Handle Request(const smLib3d::Texture &texture, const std::filesystem::path &directory, AssetTextureUsage usage,
        std::shared_ptr<const VulkanTextureCache::AssetTicket> *pending)
    {
        return cache.LoadAsset(&device, &device.Immediate(), texture, directory, usage, this, pending);
    }
    void Finish() { cache.FinishPreparedTextures(&device); }
    void UploadPrepared() { cache.UploadPreparedTextures(&device, std::chrono::seconds(10)); }
    std::string Format(Handle image)
    {
        switch (image->Desc().format)
        {
        case VK_FORMAT_R8G8B8A8_UNORM: return "rgba8";
        case VK_FORMAT_R8G8B8A8_SRGB: return "srgb8";
        case VK_FORMAT_BC4_UNORM_BLOCK: return "bc4";
        case VK_FORMAT_BC5_UNORM_BLOCK: return "bc5";
        case VK_FORMAT_BC7_UNORM_BLOCK: return "bc7";
        case VK_FORMAT_BC7_SRGB_BLOCK: return "bc7srgb";
        default: return "other";
        }
    }
    // Raw level bytes: block rows of a compressed texture.
    std::vector<unsigned char> Raw(Handle image, unsigned level, std::size_t rowBytes, int rows)
    {
        Require(image->Desc().mipLevels > level, "Mip chain incomplete");
        std::vector<unsigned char> bytes;
        Require(device.ReadImage(*image, level, 0, bytes) && bytes.size() == rowBytes * rows, "Cannot read texture");
        return bytes;
    }
    std::vector<unsigned char> Read(Handle image, unsigned level, int width, int height, bool srgb)
    {
        Require(image->Desc().format == (srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM),
            "Asset uploaded with wrong color space");
        Require(image->Desc().mipLevels > level, "Mip chain incomplete");
        Require(std::max(1u, image->Desc().width >> level) == static_cast<unsigned>(width) &&
            std::max(1u, image->Desc().height >> level) == static_cast<unsigned>(height), "Mip chain incomplete");
        std::vector<unsigned char> pixels;
        Require(device.ReadImage(*image, level, 0, pixels), "Cannot read texture");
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
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        window = SDL_CreateWindow("Asset texture test", 0, 0, 32, 32, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
        context = window ? SDL_GL_CreateContext(window) : nullptr;
        return context && InitializeOpenGLFunctions();
    }
    Handle Request(const smLib3d::Texture &texture, const std::filesystem::path &directory, AssetTextureUsage usage,
        std::shared_ptr<const OpenGLTextureCache::AssetTicket> *pending)
    {
        return cache.LoadAsset(nullptr, nullptr, texture, directory, usage, this, pending);
    }
    void Finish() { cache.FinishPreparedTextures(nullptr); }
    void UploadPrepared() { cache.UploadPreparedTextures(nullptr, std::chrono::seconds(10)); }
    std::string Format(Handle texture)
    {
        glBindTexture(GL_TEXTURE_2D, texture);
        GLint format = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_INTERNAL_FORMAT, &format);
        switch (format)
        {
        case GL_RGBA8: return "rgba8";
        case GL_SRGB8_ALPHA8: return "srgb8";
        case 0x8DBB: return "bc4";
        case 0x8DBD: return "bc5";
        case 0x8E8C: return "bc7";
        case 0x8E8D: return "bc7srgb";
        default: return "other";
        }
    }
    std::vector<unsigned char> Raw(Handle texture, unsigned level, std::size_t rowBytes, int rows)
    {
        using GetCompressed = void(APIENTRY *)(GLenum, GLint, void *);
        const auto getCompressed = reinterpret_cast<GetCompressed>(SDL_GL_GetProcAddress("glGetCompressedTexImage"));
        Require(getCompressed != nullptr, "glGetCompressedTexImage is unavailable");
        glBindTexture(GL_TEXTURE_2D, texture);
        std::vector<unsigned char> bytes(rowBytes * rows);
        getCompressed(GL_TEXTURE_2D, static_cast<GLint>(level), bytes.data());
        Require(glGetError() == GL_NO_ERROR, "Compressed readback emitted GL error");
        return bytes;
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
    // Waits for textures prepared on worker threads.
    Handle Load(const smLib3d::Texture &texture, const std::filesystem::path &directory = {}, AssetTextureUsage usage = AssetTextureUsage::Source)
    {
        const auto handle = Request(texture, directory, usage, nullptr);
        if (handle != Handle{} || usage == AssetTextureUsage::PristonColor) return handle;
        Finish();
        return Request(texture, directory, usage, nullptr);
    }
    // A block-compressed level decoded for comparison with its source.
    std::vector<unsigned char> Decode(Handle handle, unsigned level, int width, int height, BlockFormat format)
    {
        const auto rowBytes = static_cast<std::size_t>((width + 3) / 4) * BlockBytes(format);
        const auto blocks = Raw(handle, level, rowBytes, (height + 3) / 4);
        return DecompressBlocks(blocks.data(), width, height, format);
    }
    ~Gpu()
    {
        cache.Clear();
#ifdef PRISTON_RENDER_VULKAN
        device.Shutdown();
#elif !defined(PRISTON_RENDER_D3D11)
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

double Psnr(const std::vector<unsigned char> &left, const std::vector<unsigned char> &right, int channels)
{
    Require(left.size() == right.size(), "Compared images differ in size");
    double error = 0;
    std::size_t count = 0;
    for (std::size_t texel = 0; texel + 3 < left.size(); texel += 4)
        for (int channel = 0; channel < channels; ++channel)
        {
            const double difference = double(left[texel + channel]) - double(right[texel + channel]);
            error += difference * difference;
            ++count;
        }
    return error == 0 ? 99.0 : 10.0 * std::log10(255.0 * 255.0 * count / error);
}

std::filesystem::file_time_type CacheFileTime(std::filesystem::path *file)
{
    std::filesystem::file_time_type newest{};
    for (const auto &entry : std::filesystem::directory_iterator(CompressedTextureCacheDirectory()))
        if (entry.path().extension() == ".dds" && entry.last_write_time() >= newest)
        {
            newest = entry.last_write_time();
            *file = entry.path();
        }
    return newest;
}

void CheckCompression(Gpu &gpu)
{
    Require(gpu.cache.ResidentBytes() == 0, "Earlier checks left resident textures");
    smLib3d::Image color{8, 8, {}, true};
    // Each 4x4 block holds colors on one line and one coverage, as BC7 requires for exactness.
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
        {
            const int step = (x % 4) + (y % 4) * 4;
            color.rgba.insert(color.rgba.end(), {static_cast<std::uint8_t>(step * 15), static_cast<std::uint8_t>(255 - step * 15),
                static_cast<std::uint8_t>(x < 4 ? 40 : 200), static_cast<std::uint8_t>(y < 4 ? 255 : 96)});
        }
    smLib3d::Texture texture;
    texture.encodedImage = smLib3d::EncodePng(color);
    std::shared_ptr<const decltype(gpu.cache)::AssetTicket> ticket;
    Require(gpu.Request(texture, {}, AssetTextureUsage::Source, &ticket) == Gpu::Handle{} && ticket && !ticket->done,
        "A physically based texture was not prepared asynchronously");
    for (int attempt = 0; attempt < 60000 && !ticket->done; ++attempt)
    {
        gpu.UploadPrepared();
        if (!ticket->done) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    Require(ticket->done && ticket->handle != Gpu::Handle{}, "The frame upload did not complete the prepared texture");
    const auto handle = ticket->handle;
    Require(gpu.Request(texture, {}, AssetTextureUsage::Source, nullptr) == handle, "A resident prepared texture was not reused");
    Require(gpu.Format(handle) == "bc7srgb", "sRGB color was not stored as BC7 sRGB");
    const auto encoded = gpu.Decode(handle, 0, 8, 8, BlockFormat::BC7);
    Require(Psnr(encoded, color.rgba, 4) > 45.0, "BC7 color lost detail or channels");
    Require(gpu.cache.ResidentBytes() == 64 + 16 + 16 + 16, "Compressed mip memory accounting differs");

    std::filesystem::path cacheFile;
    const auto written = CacheFileTime(&cacheFile);
    Require(!cacheFile.empty(), "The compressed texture was not cached");
    gpu.cache.ReleaseOwner(&gpu);
    gpu.cache.Clear();
    const auto cached = gpu.Load(texture);
    std::filesystem::path reread;
    Require(cached != Gpu::Handle{} && CacheFileTime(&reread) == written && reread == cacheFile &&
        gpu.Decode(cached, 0, 8, 8, BlockFormat::BC7) == encoded,
        "A cached texture was encoded again or loaded different blocks");
    {
        std::ofstream corrupt(cacheFile, std::ios::binary | std::ios::trunc);
        corrupt << "not a texture";
    }
    gpu.cache.ReleaseOwner(&gpu);
    gpu.cache.Clear();
    const auto repaired = gpu.Load(texture);
    Require(repaired != Gpu::Handle{} && gpu.Format(repaired) == "bc7srgb" && std::filesystem::file_size(cacheFile) > 148,
        "A corrupt cache file was not replaced");

    smLib3d::Image normals{8, 8, {}, false};
    for (int texel = 0; texel < 64; ++texel)
        normals.rgba.insert(normals.rgba.end(), {static_cast<std::uint8_t>(96 + texel), static_cast<std::uint8_t>(160 - texel), 230, 255});
    smLib3d::Texture normalTexture;
    normalTexture.encodedImage = smLib3d::EncodePng(normals);
    const auto normal = gpu.Load(normalTexture, {}, AssetTextureUsage::Normal);
    Require(normal != Gpu::Handle{} && gpu.Format(normal) == "bc5", "Normal map was not stored as BC5");
    Require(Psnr(gpu.Decode(normal, 0, 8, 8, BlockFormat::BC5), normals.rgba, 2) > 45.0, "BC5 lost normal X/Y");

    // Two values per 4x4 block are BC4 endpoints and therefore exact.
    const auto scalarValue = [](int x, int y) { return ((x + y) % 2 ? 200 : 30) + (x < 4 ? 0 : 20) + (y < 4 ? 0 : 5); };
    smLib3d::Image packed{8, 8, {}, false};
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            packed.rgba.insert(packed.rgba.end(), {10, static_cast<std::uint8_t>(scalarValue(x, y)), 250, 255});
    smLib3d::Texture scalarTexture;
    scalarTexture.encodedImage = smLib3d::EncodePng(packed);
    scalarTexture.colorSpace = smLib3d::ColorSpace::Linear;
    const auto scalar = gpu.Load(scalarTexture, {}, AssetTextureUsage::ScalarG);
    Require(scalar != Gpu::Handle{} && gpu.Format(scalar) == "bc4", "A single-channel texture was not stored as BC4");
    const auto red = gpu.Decode(scalar, 0, 8, 8, BlockFormat::BC4);
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            Require(red[(y * 8 + x) * 4] == scalarValue(x, y), "BC4 did not hold the selected channel in red");

    const smLib3d::Image odd{6, 6, std::vector<std::uint8_t>(144, 200), false};
    smLib3d::Texture oddTexture;
    oddTexture.encodedImage = smLib3d::EncodePng(odd);
    const auto uncompressed = gpu.Load(oddTexture);
    Require(uncompressed != Gpu::Handle{} && gpu.Format(uncompressed) == "srgb8" &&
        gpu.Read(uncompressed, 0, 6, 6, true) == odd.rgba, "A texture that is not a multiple of four texels changed");
    gpu.cache.ReleaseOwner(&gpu);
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
                const auto width = static_cast<int>(decoded.width), height = static_cast<int>(decoded.height);
                const auto format = gpu.Format(handle);
                if (format == "rgba8" || format == "srgb8")
                    Require(gpu.Read(handle, 0, width, height,
                        !normal && texture.colorSpace == smLib3d::ColorSpace::Srgb) == decoded.rgba,
                        "HQ pixels changed on GPU upload/readback");
                else
                {
                    Require(format == (normal ? "bc5" : texture.colorSpace == smLib3d::ColorSpace::Srgb ? "bc7srgb" : "bc7"),
                        "HQ texture stored in an unexpected format");
                    const auto blocks = gpu.Decode(handle, 0, width, height, normal ? BlockFormat::BC5 : BlockFormat::BC7);
                    Require(Psnr(blocks, decoded.rgba, normal ? 2 : 4) > 30.0, "HQ block compression lost the image");
                }
                gpu.cache.ReleaseOwner(&gpu);
            }
    }
}
}

int main(int argc, char **argv)
{
    try
    {
        const auto cache = std::filesystem::temp_directory_path() /
            ("priston-block-cache-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        struct Cleanup
        {
            std::filesystem::path path;
            ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
        } cleanup{cache};
        SetCompressedTextureCacheDirectory(cache);
        Gpu gpu;
        if (!gpu.Init()) return 77;
        Check(gpu);
        CheckCompression(gpu);
        if (argc == 2) CheckHq(gpu, argv[1]);
        return 0;
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
