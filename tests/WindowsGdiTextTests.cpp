#include "render/bridge/GameRenderDevice.h"

#include <cstdio>
#include <stdexcept>
#include <cstring>
#include <vector>
#include <chrono>
#include <cstdlib>
#include <new>

namespace
{
// Count only C++ new calls on the benchmark's submitting thread, not driver/GDI
// allocations or background threads. This is test instrumentation, not a hook
// in the renderer. Aligned allocations are outside this counter's scope.
thread_local bool countAllocations = false;
thread_local std::size_t allocationCount = 0;
}

void* operator new(std::size_t bytes)
{
    void* memory = std::malloc(bytes ? bytes : 1);
    if(!memory) throw std::bad_alloc();
    if(countAllocations) ++allocationCount;
    return memory;
}
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

#include "render/backends/vulkan/VulkanUiRenderer.h"
#include "render/backends/vulkan/VulkanUiTextureCache.h"

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }
int smPlayWindowMessage() { return 0; }
DWORD dwPlayTime = 0;

namespace
{
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}

constexpr int width = 240, height = 60;

void CheckVulkan(const unsigned char* pixels)
{
    using namespace Priston::Render;
    Vulkan::Device device;
    if(!device.Initialize(nullptr, width, height, false, true))
    {
        std::printf("No Vulkan 1.3 device; Vulkan text case skipped\n");
        return;
    }
    {
        Vulkan::ImageDesc desc;
        desc.width = width;
        desc.height = height;
        desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        auto target = device.CreateImage(desc, "gdi text target");
        Require(target != nullptr, "Vulkan render target failed");
        VulkanUiTextureCache textures;
        const auto* texture = textures.CreateFromRgba(&device, "gdi-test", pixels, width, height);
        Require(texture != nullptr, "Vulkan GDI texture upload failed");
        VulkanUiRenderer renderer;
        Require(renderer.Initialize(&device), "Vulkan UI renderer initialization failed");
        Vulkan::Context& context = device.Immediate();
        context.SetRenderTarget(target.get());
        const float clear[] = {0.25f, 0.5f, 0.75f, 1};
        context.ClearColor(0, clear);
        context.SetScissor(0, 0, width, height);
        renderer.Begin(&context, width, height);
        renderer.DrawQuad({0, 0, float(width), float(height)}, 0, 0, 1, 1, 0xffffffffu, texture);
        renderer.End(&context);
        std::vector<unsigned char> output;
        Require(device.ReadImage(*target, 0, 0, output) && output.size() == std::size_t(width) * height * 4,
            "Vulkan readback failed");
        bool correct = true;
        for(int i = 0; i < width * height; ++i)
            for(int c = 0; c < 3; ++c)
            {
                const int expected = pixels[i * 4 + 3] ? pixels[i * 4 + c] : int(clear[c] * 255 + 0.5f);
                correct = correct && std::abs(int(output[i * 4 + c]) - expected) <= 1;
            }
        Require(correct, "Vulkan text or transparent background rendered incorrectly");
        renderer.Shutdown();
        textures.Clear();
        device.Flush();
    }
    device.Shutdown();
}

void PaintLabel(HDC dc, COLORREF color, bool drawText, int x, int y)
{
    HFONT font = CreateFontA(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH, "Comic Sans MS");
    Require(font != nullptr, "CreateFont failed");
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    const char* text = "Priston Tale 123";
    if(drawText)
    {
        RECT bounds{x, y, width, height};
        Require(DrawTextA(dc, text, -1, &bounds, DT_LEFT | DT_TOP | DT_SINGLELINE) > 0, "DrawText failed");
    }
    else
        Require(TextOutA(dc, x, y, text, static_cast<int>(std::strlen(text))) != FALSE, "TextOut failed");
    SelectObject(dc, oldFont);
    DeleteObject(font);
}

template<class Canvas>
void DrawLabel(Canvas& surface, COLORREF color, bool drawText, int x = 8, int y = 8)
{
    HDC dc = nullptr;
    Require(surface.GetDC(&dc) == S_OK, "GetDC failed");
    PaintLabel(dc, color, drawText, x, y);
    Require(surface.ReleaseDC(dc) == S_OK, "ReleaseDC failed");
}

void DrawScreenLabel(COLORREF color, bool drawText, int x = 8, int y = 8)
{
    HDC dc = nullptr;
    Require(renderDevice.GetUiTextDC(&dc) == S_OK, "screen DC failed");
    PaintLabel(dc, color, drawText, x, y);
    Require(renderDevice.ReleaseUiTextDC(dc) == S_OK, "screen upload failed");
}

template<class Canvas>
void CheckText(COLORREF color, bool drawText)
{
    Canvas surface(width, height);
    DrawLabel(surface, color, drawText);
    UiImagePixels desc{};
    Require(surface.ReadPixels(&desc) == S_OK, "surface read failed");
    const auto* pixels = static_cast<const unsigned char*>(desc.pixels);
    int covered = 0;
    for(int y = 0; y < height; ++y)
        for(int x = 0; x < width; ++x)
        {
            const auto* p = pixels + y * desc.pitchBytes + x * 4;
            if(p[3]) ++covered;
            if(x < 8 || y < 8 || y >= 30)
                Require(p[3] == 0, "GDI text made the untouched background opaque");
        }
    Require(covered > 50, "GDI text has no visible alpha coverage");
    CheckVulkan(pixels);
}

void CheckSurfaceLifetime()
{
    UiTextCanvas screen(width, height);
    DrawLabel(screen, RGB(255, 255, 255), false);
    HDC dc = nullptr;
    Require(screen.GetDC(&dc) == S_OK && screen.ReleaseDC(dc) == S_OK, "empty screen DC failed");
    UiImagePixels desc{};
    Require(screen.ReadPixels(&desc) == S_OK, "screen read failed");
    const auto* pixels = static_cast<const unsigned char*>(desc.pixels);
    for(int i = 0; i < width * height; ++i)
        Require(pixels[i * 4 + 3] == 0, "old screen text left a trail");

    UiImage dynamic(width, height);
    Require(dynamic.ReadPixels(&desc) == S_OK, "dynamic read failed");
    auto* writable = static_cast<unsigned char*>(desc.pixels);
    writable[0] = 23; writable[1] = 47; writable[2] = 89; writable[3] = 128;
    const std::vector<unsigned char> before(writable, writable + width * height * 4);
    Require(dynamic.GetDC(&dc) == S_OK && dynamic.ReleaseDC(dc) == S_OK, "empty dynamic DC failed");
    Require(std::memcmp(before.data(), writable, before.size()) == 0,
        "untouched dynamic pixels lost their original color or alpha");
}

void CheckScreenDamage()
{
    // Compare the optimized screen path with the full bitmap path, including
    // partly clipped glyphs and two DCs drawing at different positions.
    for(const POINT position : {POINT{-9, -3}, POINT{width - 25, height - 10}, POINT{60, 25}})
    {
        UiTextCanvas screen(width, height);
        UiImage reference(width, height);
        DrawLabel(screen, RGB(255, 0, 0), false);
        DrawLabel(screen, RGB(0, 0, 0), false, position.x, position.y);
        DrawLabel(reference, RGB(0, 0, 0), false, position.x, position.y);
        UiImagePixels actual{}, expected{};
        Require(screen.ReadPixels(&actual) == S_OK && reference.ReadPixels(&expected) == S_OK,
            "damage comparison read failed");
        Require(std::memcmp(actual.pixels, expected.pixels, width * height * 4) == 0,
            "screen damage tracking clipped text or retained the previous DC's pixels");
    }
}

void CheckSparseOverlay()
{
    // F9 writes widely separated columns into one DC. Compare every byte with
    // ordinary image rasterization, then shrink and clear the transient damage.
    constexpr int overlayWidth = 1919, overlayHeight = 1009;
    UiTextCanvas screen(overlayWidth, overlayHeight);
    for(int layout = 0; layout < 3; ++layout)
    {
        UiImage reference(overlayWidth, overlayHeight);
        HDC actualDc = nullptr, referenceDc = nullptr;
        Require(screen.GetDC(&actualDc) == S_OK && reference.GetDC(&referenceDc) == S_OK,
            "sparse overlay acquisition failed");
        for(HDC dc : {actualDc, referenceDc})
        {
            SetBkMode(dc, TRANSPARENT);
            const char text[] = "FPS 87.3 | Ricarten | NPC \xe7\xe3\xe9";
            if(layout == 0)
            {
                for(int row = 0; row < 32; ++row)
                {
                    const int y = row * 23 - 3;
                    SetTextColor(dc, RGB(0, 0, 0));
                    Require(TextOutA(dc, 5, y + 1, text, sizeof(text) - 1) != FALSE,
                        "overlay shadow failed");
                    SetTextColor(dc, RGB(247, 191, 73));
                    Require(TextOutA(dc, 4, y, text, sizeof(text) - 1) != FALSE,
                        "overlay foreground failed");
                    SetBkMode(dc, row == 16 ? OPAQUE : TRANSPARENT);
                    SetBkColor(dc, RGB(23, 47, 89));
                    SetTextColor(dc, RGB(0, 0, 0));
                    Require(TextOutA(dc, overlayWidth - 185, y, text, sizeof(text) - 1) != FALSE,
                        "clipped overlay column failed");
                    SetBkMode(dc, TRANSPARENT);
                }
            }
            else if(layout == 1)
            {
                SetTextColor(dc, RGB(20, 90, 230));
                Require(TextOutA(dc, 800, overlayHeight - 8, text, sizeof(text) - 1) != FALSE,
                    "small overlay failed");
            }
        }
        Require(screen.ReleaseDC(actualDc) == S_OK && reference.ReleaseDC(referenceDc) == S_OK,
            "sparse overlay release failed");
        UiImagePixels actual{}, expected{};
        Require(screen.ReadPixels(&actual) == S_OK && reference.ReadPixels(&expected) == S_OK,
            "sparse overlay read failed");
        Require(std::memcmp(actual.pixels, expected.pixels, overlayWidth * overlayHeight * 4) == 0,
            "sparse overlay changed pixels or left old text after shrinking");
    }
}

void CheckUploadPath(bool benchmark)
{
    struct NativeWindow
    {
        HWND handle = CreateWindowExW(0, L"STATIC", L"Priston GDI upload fixture", WS_OVERLAPPEDWINDOW,
            0, 0, 320, 120, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        ~NativeWindow() { if(handle) DestroyWindow(handle); }
    } window;
    Require(window.handle != nullptr, "upload fixture window failed");
    struct ReleaseRenderer
    {
        ~ReleaseRenderer() { countAllocations = false; renderDevice.Shutdown(); }
    } release;
    Require(renderDevice.Create() && renderDevice.SetDisplayMode(window.handle, 320, 120, 32),
        "GDI upload bridge initialization failed");
    renderDevice.ConfigurePostEffects(false, 0, false, 0);

    // Exercise multiple pending labels, changing crop sizes, empty draws and
    // surface recreation. Existing pixel tests verify the conversion/alpha;
    // this check also traverses the real bridge's texture packing/upload branch.
    for(int screenWidth : {320,480,240,320})
    {
        Require(renderDevice.Resize(screenWidth,120), "GDI surface resize failed");
        for(int frame = 0; frame < 3; ++frame)
        {
            renderDevice.BeginScene();
            DrawScreenLabel(RGB(255,0,0), false);
            DrawScreenLabel(RGB(0,0,0), false, width - 25, height - 10);
            DrawScreenLabel(RGB(255,255,255), true, -9,-3);
            HDC dc = nullptr;
            Require(renderDevice.GetUiTextDC(&dc) == S_OK && renderDevice.ReleaseUiTextDC(dc) == S_OK, "empty upload DC failed");
            Require(renderDevice.Flip(), "GDI upload frame failed");
        }
    }
    if(!benchmark) return;
    Require(renderDevice.Resize(1920,1009), "benchmark surface resize failed");
    constexpr int frames = 100, labels = 32;
    for(int sample = 0; sample < 7; ++sample)
    {
        double elapsed = 0;
        allocationCount = 0;
        for(int frame = 0; frame < frames; ++frame)
        {
            renderDevice.BeginScene();
            countAllocations = true;
            const auto start = std::chrono::steady_clock::now();
            for(int label = 0; label < labels; ++label)
                DrawScreenLabel(RGB(255,255,255), false);
            elapsed += std::chrono::duration<double,std::milli>(
                std::chrono::steady_clock::now() - start).count();
            countAllocations = false;
            // Deferred draws, post composition and presentation are outside the
            // timer. GetDC, GDI text, crop packing and uploads are included.
            Require(renderDevice.Flip(), "benchmark frame failed");
        }
        std::printf("sample=%d contexts=32 width=1920 height=1009 upload_cpu_ms=%.6f cpp_new_per_frame=%.3f\n",
            sample, elapsed / frames, double(allocationCount) / frames);
    }
}
}

int main(int argc, char** argv)
{
    try
    {
        if(argc == 2 && std::strcmp(argv[1], "--benchmark-upload") == 0)
        {
            CheckUploadPath(true);
            return 0;
        }
        if(argc == 2 && std::strcmp(argv[1], "--benchmark") == 0)
        {
            UiTextCanvas screen(1920, 1009);
            for(int sample = 0; sample < 6; ++sample)
            {
                const auto start = std::chrono::steady_clock::now();
                for(int frame = 0; frame < 10; ++frame)
                    for(int label = 0; label < 32; ++label)
                        DrawLabel(screen, RGB(255, 255, 255), false);
                const double milliseconds = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start).count() / 10;
                std::printf("sample=%d contexts=32 width=1920 height=1009 cpu_ms=%.6f\n", sample, milliseconds);
            }
            return 0;
        }
        for(bool drawText : {false, true})
        {
            for(auto color : {RGB(255,255,255), RGB(220,60,30), RGB(0,0,0)})
            {
                CheckText<UiImage>(color, drawText);
                CheckText<UiTextCanvas>(color, drawText);
            }
        }
        CheckSurfaceLifetime();
        CheckScreenDamage();
        CheckSparseOverlay();
        CheckUploadPath(false);
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
