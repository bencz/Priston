#include "presentation/ui/RenderDebugOverlay.h"
#include "render/bridge/GameRenderDevice.h"
#include "render/resources/CaptureImage.h"

#include <algorithm>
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
struct Draw { int x, y, width, height; std::string text; };
std::vector<Draw> draws;
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}
}

// Use the actual font metrics and rasterizer, recording submitted positions.
int dsTextLineOut(HDC dc, int x, int y, const char* text, int count)
{
    SIZE size{};
    Require(GetTextExtentPoint32(dc, text, count, &size), "font measurement failed");
    draws.push_back({x, y, static_cast<int>(size.cx), static_cast<int>(size.cy), std::string(text, count)});
    return TextOut(dc, x, y, text, count);
}

void Test(int width, int fontHeight, const char* capturePath)
{
    using namespace Priston::Presentation;
    UiImage surface(width, 600);
    HDC dc = nullptr;
    Require(surface.GetDC(&dc) == S_OK, "surface context creation failed");
    HFONT font = CreateFont(fontHeight, 0, 0, 0, FW_THIN, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE, "MS Sans Serif");
    Require(font != nullptr, "fixture font creation failed");
    auto oldFont = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    draws.clear();
    Priston::Render::RenderDiagnostics stats;
    stats.valid = true;
    stats.frameMs = 16.4; stats.cpuSubmitMs = 3.1; stats.cpuWaitMs = 12.5; stats.presentMs = 8.0;
    stats.worldDraws = 266; stats.shadowDraws = 120; stats.triangles = 132678;
    stats.testedBatches = 500; stats.rejectedBatches = 234;
    stats.constantUpdates = 32; stats.constantBytes = 25088;
    stats.paletteBytes = 8192; stats.textureBytes = 334ull * 1024 * 1024;
    stats.width = width; stats.height = 600; stats.sampleCount = 8;
    stats.swapInterval = 0; stats.frameRateLimit = 144;
    stats.actorTimingsValid = true;
    stats.actorPrepareMs = 1.25; stats.actorCaptureMs = 0.75;
    stats.actorSubmissions = 50; stats.skinnedDraws = 125;
    stats.skinnedShadowRejected = 7; stats.skinnedShadowTested = 300;
    stats.pointShadowCandidates = 23; stats.pointShadowResidents = 16; stats.pointShadowUpdates = 4;
    stats.gpu.enabled = stats.gpu.available = true;
    stats.gpu.ageFrames = 3;
    stats.gpu.sample.frameId = 101;
    stats.gpu.sample.validPassMask = Priston::Render::GpuProfilePassBit(Priston::Render::GpuProfilePass::World) |
        Priston::Render::GpuProfilePassBit(Priston::Render::GpuProfilePass::PointShadows) |
        Priston::Render::GpuProfilePassBit(Priston::Render::GpuProfilePass::Frame) |
        Priston::Render::GpuProfilePassBit(Priston::Render::GpuProfilePass::Composition);
    stats.gpu.sample.milliseconds[static_cast<unsigned>(Priston::Render::GpuProfilePass::Composition)] = 0.75;
    stats.gpu.sample.milliseconds[0] = 4.25;
    stats.gpu.sample.milliseconds[static_cast<unsigned>(Priston::Render::GpuProfilePass::Frame)] = 8.5;
    stats.gpu.sample.milliseconds[static_cast<unsigned>(Priston::Render::GpuProfilePass::PointShadows)] = 1.25;
    int y = DrawRenderDebugOverlay(dc, 8, 10, width - 16, stats);
    y = DrawRenderDebugText(dc, 8, y, width - 16,
        "Stage: field/forest/fore-1.ase, field/ricarten/village-2.ase");
    y = DrawRenderDebugText(dc, 8, y, width - 16, "World Time: 16:04");
    const std::string path = "Model: char/tmABCD/" + std::string(240, 'W') + "/A023.ini";
    const auto firstPathDraw = draws.size();
    y = DrawRenderDebugText(dc, 8, y, width - 16, path.c_str());
    Require(y < 600, "debug fixture overflowed its vertical area");
    Require(draws.size() % 2 == 0 && !draws.empty(), "missing shadow/foreground pairs");
    // Wrapping depends on the font's metrics and drops the spaces where it
    // breaks: search the foreground lines without spaces.
    const auto squeeze = [](std::string text) {
        text.erase(std::remove(text.begin(), text.end(), ' '), text.end());
        return text;
    };
    std::string shown;
    for(std::size_t index = 1; index < draws.size(); index += 2)
        shown += squeeze(draws[index].text);
    const auto has = [&](const char* text) { return shown.find(squeeze(text)) != std::string::npos; };
    const bool missingShadows = has("n/a / n/a / n/a"), gpuAge = has("sample age: 3 frames");
    const bool localShadow = has("local 1.25"), localMaps = has("23 candidates | 16 valid maps | 4 refreshed");
    const bool actorCounts = has("50 submissions | 125 skinned draws");
    const bool actorTimes = has("prepare 1.25 ms | capture 0.75 ms");
    const bool wait = has("CPU submit: 3.10 ms | Wait (GPU/display): 12.50 ms");
    const bool composition = has("bloom n/a | adapt n/a | compose 0.75");
    Require(missingShadows && gpuAge && localShadow, "GPU overlay fabricated missing passes or hid local shadows/query latency");
    Require(actorCounts && actorTimes, "actor diagnostics are missing or mislabeled");
    Require(localMaps, "local shadow residency/scheduling diagnostics are missing");
    Require(wait, "the frame-latency wait is not shown apart from CPU submission");
    Require(composition, "composition GPU spans are missing");
    for(std::size_t i = 1; i < draws.size(); i += 2)
    {
        const auto& draw = draws[i];
        Require(draw.x >= 8 && draw.x + draw.width <= width - 8, "debug text exceeded its width");
        Require(draws[i - 1].x == draw.x + 1 && draws[i - 1].y == draw.y + 1,
            "text shadow misaligned");
        if(i > 1)
            Require(draw.y >= draws[i - 2].y + draws[i - 2].height,
                "debug lines overlapped vertically");
    }
    std::string reconstructed;
    for(std::size_t i = firstPathDraw + 1; i < draws.size(); i += 2)
        reconstructed += draws[i].text;
    // Spaces at wrap boundaries may be removed, but the model path is intact.
    const auto colon = reconstructed.find(':');
    Require(colon != std::string::npos, "model label missing");
    const auto modelStart = reconstructed.find("char/");
    Require(modelStart != std::string::npos && reconstructed.substr(modelStart) == path.substr(7),
        "wrapped model path lost characters");
    SelectObject(dc, oldFont);
    surface.ReleaseDC(dc);
    DeleteObject(font);
    if(capturePath)
    {
        UiImagePixels pixels{};
        Require(surface.MapPixels(nullptr, &pixels) == S_OK, "surface readback failed");
        const int stride = (width * 3 + 3) & ~3;
        std::vector<unsigned char> bgr(stride * 600);
        for(int row = 0; row < 600; ++row)
            for(int column = 0; column < width; ++column)
            {
                auto* rgba = static_cast<unsigned char*>(pixels.pixels) + row * pixels.pitchBytes + column * 4;
                auto* output = bgr.data() + row * stride + column * 3;
                output[0] = rgba[2]; output[1] = rgba[1]; output[2] = rgba[0];
            }
        surface.UnmapPixels();
        Require(Priston::Render::Capture::Save(capturePath, width, 600, bgr, false), "capture failed");
    }
}

int main(int argc, char** argv)
{
    try
    {
        for(int width : {800, 1920, 2560})
            for(int fontHeight : {13, 18})
                Test(width, fontHeight, argc == 2 && width == 800 && fontHeight == 13 ? argv[1] : nullptr);
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
