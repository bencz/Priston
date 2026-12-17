#include "render/bridge/GameRenderDevice.h"
#include "render/scene/RenderSystem.h"
#include "render/shared/HdrComposition.h"
#include "RenderTestMain.h"

#ifndef _WIN32
#include "platform/win32_compat/windows.h"
#endif

#include <cstring>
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
    // A text session clears its pixels once they are uploaded: an empty session and a later one drawing elsewhere bring
    // back nothing of an earlier frame's text.
    {
        const auto session = [](int x, int y, const char* text) {
            HDC dc = nullptr;
            Require(renderDevice.GetUiTextDC(&dc) == S_OK, "GetDC failed");
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(255, 40, 40));
            if(text) TextLine(dc, x, y, text, static_cast<int>(std::strlen(text)));
            Require(renderDevice.ReleaseUiTextDC(dc) == S_OK, "ReleaseDC failed");
        };
        const auto redIn = [](const std::vector<unsigned char>& frame, int left, int top, int right, int bottom) {
            int red = 0;
            for(int y = top; y < bottom; ++y)
                for(int x = left; x < right; ++x)
                    red += At(frame, x, y)[0] > 128 && At(frame, x, y)[1] < 100;
            return red;
        };
        renderDevice.BeginScene();
        session(600, 500, "Earlier frame");
        renderDevice.FlushUi();
        const auto earlier = Present();
        renderDevice.BeginScene();
        session(0, 0, nullptr);
        session(900, 620, "Later frame");
        renderDevice.FlushUi();
        const auto later = Present();
        Require(redIn(earlier, 590, 490, 760, 530) > 20, "the earlier frame's text did not show");
        Require(redIn(later, 590, 490, 760, 530) == 0 && redIn(later, 890, 610, 1060, 650) > 20,
            "a text session brought back an earlier session's pixels");
    }
    // A name plate drawn from the label cache shows the same pixels as its text drawn through the screen text canvas,
    // and later frames draw the cached image without rasterizing it again.
    const auto plate = [](bool cached) {
        renderDevice.BeginScene();
        if(cached)
        {
            UiTextLabel label;
            label.Color(RGB(255, 220, 100));
            label.Text(400, 300, "Bencz the Knight", 16);
            label.Color(RGB(120, 200, 255));
            label.Text(410, 318, "Clan of the Sea", 15);
            Require(renderDevice.DrawUiTextLabel(label) == S_OK, "label draw failed");
        }
        else
        {
            HDC dc = nullptr;
            Require(renderDevice.GetUiTextDC(&dc) == S_OK, "GetDC failed");
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(255, 220, 100));
            TextLine(dc, 400, 300, "Bencz the Knight", 16);
            SetTextColor(dc, RGB(120, 200, 255));
            TextLine(dc, 410, 318, "Clan of the Sea", 15);
            Require(renderDevice.ReleaseUiTextDC(dc) == S_OK, "ReleaseDC failed");
        }
        renderDevice.FlushUi();
        return Present();
    };
    const auto direct = plate(false);
    const auto first = plate(true);
    const auto rasterized = renderDevice.GetRenderDiagnostics().textLabelsRasterized;
    const auto again = plate(true);
    int differing = 0, inked = 0;
    for(int y = 290; y < 345; ++y)
        for(int x = 390; x < 540; ++x)
        {
            const auto* a = At(direct, x, y);
            const auto* b = At(again, x, y);
            inked += a[0] > 128 || a[2] > 128;
            differing += std::abs(a[0] - b[0]) > 2 || std::abs(a[1] - b[1]) > 2 || std::abs(a[2] - b[2]) > 2;
        }
    std::printf("label: %d inked pixels, %d differ from the canvas text\n", inked, differing);
    Require(inked > 100, "the name plate text did not show");
    Require(differing == 0 && first == again, "the cached label does not show the canvas text");
    Require(rasterized >= 1 && renderDevice.GetRenderDiagnostics().textLabelsRasterized == rasterized &&
        renderDevice.GetRenderDiagnostics().textLabelsCached >= 1, "a cached label was rasterized again");
    // Forty new labels at once: sixteen are rasterized a frame and the rest wait for the next frames.
    {
        const auto crowd = []() {
            renderDevice.BeginScene();
            for(int index = 0; index < 40; ++index)
            {
                char name[24];
                std::snprintf(name, sizeof(name), "Crowd member %d", index);
                UiTextLabel label;
                label.Color(RGB(255, 255, 255));
                label.Text(20 + (index % 8) * 150, 40 + (index / 8) * 24, name, static_cast<int>(std::strlen(name)));
                Require(renderDevice.DrawUiTextLabel(label) == S_OK, "crowd label draw failed");
            }
            renderDevice.FlushUi();
            Present();
            return renderDevice.GetRenderDiagnostics();
        };
        const auto before = renderDevice.GetRenderDiagnostics();
        const auto firstFrame = crowd();
        const auto secondFrame = crowd();
        const auto thirdFrame = crowd();
        const auto fourthFrame = crowd();
        Require(firstFrame.textLabelsRasterized - before.textLabelsRasterized == RenderDevice::kUiTextLabelsCreatedPerFrame &&
            firstFrame.textLabelsDeferred - before.textLabelsDeferred == 40 - RenderDevice::kUiTextLabelsCreatedPerFrame,
            "a crowd's labels were not rasterized sixteen a frame");
        Require(secondFrame.textLabelsRasterized - firstFrame.textLabelsRasterized == 16 &&
            thirdFrame.textLabelsRasterized - secondFrame.textLabelsRasterized == 8 &&
            fourthFrame.textLabelsRasterized == thirdFrame.textLabelsRasterized &&
            fourthFrame.textLabelsDeferred == thirdFrame.textLabelsDeferred, "deferred labels did not follow");
    }
    if(benchmark)
    {
        // Fifty name plates of two lines a frame, through the screen text canvas and through the label cache.
        const auto plates = [](bool cached) {
            renderDevice.BeginScene();
            char name[32], clan[32];
            for(int index = 0; index < 50; ++index)
            {
                const int x = 20 + (index % 10) * 120, y = 60 + (index / 10) * 120;
                const int nameLength = std::snprintf(name, sizeof(name), "Player %02d", index);
                const int clanLength = std::snprintf(clan, sizeof(clan), "Clan %02d", index % 7);
                if(cached)
                {
                    UiTextLabel label;
                    label.Color(RGB(255, 255, 255));
                    label.Text(x, y, name, nameLength);
                    label.Color(RGB(255, 220, 100));
                    label.Text(x, y + 16, clan, clanLength);
                    renderDevice.DrawUiTextLabel(label);
                    continue;
                }
                HDC dc = nullptr;
                renderDevice.GetUiTextDC(&dc);
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, RGB(255, 255, 255));
                TextLine(dc, x, y, name, nameLength);
                SetTextColor(dc, RGB(255, 220, 100));
                TextLine(dc, x, y + 16, clan, clanLength);
                renderDevice.ReleaseUiTextDC(dc);
            }
            renderDevice.FlushUi();
        };
        for(const bool cached : {false, true, false, true})
        {
            for(int i = 0; i < 10; ++i) { plates(cached); renderDevice.Flip(); }
            const auto start = std::chrono::steady_clock::now();
            for(int i = 0; i < 60; ++i) plates(cached);
            const double ms = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - start).count() / 60;
            renderDevice.Flip();
            std::printf("plates=%s ms=%.3f\n", cached ? "cached" : "canvas", ms);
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
