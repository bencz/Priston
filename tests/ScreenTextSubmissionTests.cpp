#include "render/bridge/GameRenderDevice.h"
#include "render/scene/RenderSystem.h"
#include "render/shared/HdrComposition.h"
#include "RenderTestMain.h"

#ifndef _WIN32
#include "platform/win32_compat/windows.h"
#endif

#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char*) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
constexpr int width = 1280, height = 720;

void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}

void TextLine(HDC dc, int x, int y, const char* text, int count)
{
#ifdef _WIN32
    Require(TextOutA(dc, x, y, text, count) != FALSE, "TextOut failed");
#else
    Require(TextOut(dc, x, y, text, count), "TextOut failed");
#endif
}

void Draw()
{
    renderDevice.BeginScene();
    // dsDrawColorBox uses these typed untextured vertices for inventory cells.
    const Priston::Render::ScreenVertex cells[] = {{300,100,0,1,0x80ff0000u,0,0,0}, {300,140,0,1,0x80ff0000u,0,0,1},
        {340,100,0,1,0x80ff0000u,0,1,0}, {340,140,0,1,0x80ff0000u,0,1,1}};
    renderDevice.SetBlendEnabled(true);
    renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);
    renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceAlpha);
    renderDevice.SetMaterialLayer(0, Priston::Render::TextureOperation::Modulate);
    renderDevice.SetTexture(0, nullptr);
    Require(SUCCEEDED(renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleStrip, cells, 4)),
        "Solid inventory cell rejected");
    for(int i = 0; i < 2; ++i)
    {
        HDC dc = nullptr;
        Require(renderDevice.GetUiTextDC(&dc) == S_OK, "GetDC failed");
        SetTextColor(dc, RGB(255, 255, 255));
        TextLine(dc, 8, 8 + i * 18, "GPU atlas text: 0123456789", 26);
        Require(renderDevice.ReleaseUiTextDC(dc) == S_OK, "ReleaseDC failed");
    }
    renderDevice.FlushUi();
}

// Presents the frame and returns it as shown, HUD included, top row first.
std::vector<unsigned char> Present()
{
    auto* system = Priston::Render::GetModernRenderSystem();
    Require(system != nullptr, "render bridge has no render system");
    system->CaptureNextComposition(true);
    Require(renderDevice.Flip(), "presentation failed");
    // Flip finishes the frame on the frame thread; the accessor waits for it.
    system = Priston::Render::GetModernRenderSystem();
    std::vector<unsigned char> pixels;
    int capturedWidth = 0, capturedHeight = 0;
    Require(system->CapturedComposition(pixels, capturedWidth, capturedHeight) && capturedWidth == width &&
        capturedHeight == height, "presentation capture failed");
    return pixels;
}

const unsigned char* At(const std::vector<unsigned char>& pixels, int x, int y)
{
    return pixels.data() + (static_cast<std::size_t>(y) * width + x) * 4;
}

// Interface drawn before the frame's end shares the scene's composition; bloom
// of surrounding colour may tint it.
bool PresentedRed(const unsigned char* pixel)
{
    const float red[4] = {1, 0, 0, 1};
    unsigned char expected[4] = {};
    Priston::Render::DisplayByteColor(red, Priston::Render::HdrCompositionSettings{}, expected);
    return std::abs(pixel[0] - expected[0]) <= 8 && pixel[1] < 96 && pixel[2] < 96;
}

void Initialize(Priston::Platform::NativeWindowHandle window)
{
    Require(renderDevice.Create() && renderDevice.SetDisplayMode(window, width, height, 32),
        "render bridge initialization failed");
    renderDevice.ConfigurePostEffects(false, 0, false, 0);
}

void Run(Priston::Platform::NativeWindowHandle window, bool benchmark)
{
    struct Release
    {
        ~Release() { renderDevice.Shutdown(); }
    } release;
    Initialize(window);
    Draw();
    std::vector<unsigned char> pixels = Present();
    const auto* cell = At(pixels, 320, 120);
    Require(cell[0] >= 100 && cell[1] < 20 && cell[2] < 20, "Untextured red inventory cell disappeared");
    std::uint64_t hash = 1469598103934665603ull;
    bool hasText = false;
    for(unsigned char byte : pixels) hash = (hash ^ byte) * 1099511628211ull;
    for(int y = 0; y < 48; ++y)
        for(int x = 8; x < 240; ++x)
            hasText = hasText || At(pixels, x, y)[0] > 128;
    Require(hasText, "GPU text disappeared");
    std::printf("pixelHash=%llu\n", static_cast<unsigned long long>(hash));
    if(benchmark)
    {
        for(int i = 0; i < 10; ++i) { Draw(); renderDevice.Flip(); }
        for(int sample = 0; sample < 5; ++sample)
        {
            const auto start = std::chrono::steady_clock::now();
            for(int i = 0; i < 30; ++i) { Draw(); renderDevice.Flip(); }
            const double ms = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - start).count() / 30;
            std::printf("sample=%d ms=%.6f\n", sample, ms);
        }
    }
    // CPU-produced images (including video) require explicit UI submission;
    // acquiring/releasing a text context cannot publish image pixels.
    UiImage image(width, height);
    UiImagePixels description{};
    Require(image.MapPixels(nullptr, &description) == S_OK, "image map failed");
    auto* rgba = static_cast<unsigned char*>(description.pixels);
    for(int y = 80; y < 96; ++y)
        for(int x = 80; x < 96; ++x)
        {
            auto* pixel = rgba + y * description.pitchBytes + x * 4;
            pixel[0] = 255; pixel[1] = pixel[2] = 0; pixel[3] = 255;
        }
    image.UnmapPixels();
    Draw();
    Require(renderDevice.DrawImage(nullptr, &image, nullptr) == S_OK, "CPU image submission failed");
    renderDevice.FlushUi();
    pixels = Present();
    Require(PresentedRed(At(pixels, 88, 88)), "explicit CPU image write was not presented");
    // The CPU image outlives the device; cached GPU IDs must not alias an
    // unrelated texture registered at the same index after reinitializing.
    renderDevice.Shutdown();
    Initialize(window);
    UiImage decoy(1, 1);
    decoy.FillRectangle(nullptr, 0x00ff0000u); // blue in CPU RGB byte order
    renderDevice.BeginScene();
    Require(renderDevice.DrawImage(nullptr, &decoy, nullptr) == S_OK &&
        renderDevice.DrawImage(nullptr, &image, nullptr) == S_OK, "image generation submission failed");
    renderDevice.FlushUi();
    pixels = Present();
    Require(PresentedRed(At(pixels, 88, 88)), "CPU image reused a stale GPU texture ID");
}
} // namespace

int main(int argc, char** argv)
{
    const bool benchmark = argc == 2 && std::string(argv[1]) == "--benchmark";
    return RunRenderTest(L"Screen text fixture", width, height,
        [&](Priston::Platform::NativeWindowHandle window) { Run(window, benchmark); });
}
