#include "presentation/ui/RenderDebugOverlay.h"

#include "presentation/ui/drawing/drawsub.h"
#include "render/profiling/RenderDiagnostics.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace
{
int MeasureText(HDC hdc, const char* text, int count)
{
    SIZE extent = {};
    if(GetTextExtentPoint32(hdc, text, count, &extent))
        return extent.cx;
    return count * 7;
}

int LineAdvance(HDC hdc)
{
    TEXTMETRIC metrics = {};
    return std::max(14, GetTextMetrics(hdc, &metrics) ? static_cast<int>(metrics.tmHeight) : 14) + 2;
}

bool IsBreakAfter(char value)
{
    return value == ' ' || value == '/' || value == '\\' || value == ':';
}

void DrawShadowed(HDC hdc, int x, int y, const char* text, int count, COLORREF color)
{
    SetTextColor(hdc, RGB(0, 0, 0));
    dsTextLineOut(hdc, x + 1, y + 1, text, count);
    SetTextColor(hdc, color);
    dsTextLineOut(hdc, x, y, text, count);
}

void FormatBytes(char* output, std::size_t outputSize, std::uint64_t bytes,
    const char* unit, double divisor)
{
    std::snprintf(output, outputSize, "%.1f %s", static_cast<double>(bytes) / divisor, unit);
}

void FormatGpu(char* output, std::size_t size,
    const Priston::Render::GpuFrameProfileSample& sample, Priston::Render::GpuProfilePass pass)
{
    const auto index = static_cast<std::size_t>(pass);
    if((sample.validPassMask & Priston::Render::GpuProfilePassBit(pass)) &&
        std::isfinite(sample.milliseconds[index]))
        std::snprintf(output, size, "%.2f", sample.milliseconds[index]);
    else
        std::snprintf(output, size, "n/a");
}
}

namespace Priston::Presentation
{
int DrawRenderDebugText(HDC hdc, int x, int y, int width, const char* text, COLORREF color)
{
    if(!hdc || !text || !text[0])
        return y;

    const int lineAdvance = LineAdvance(hdc);
    const int availableWidth = std::max(1, width);
    const char* cursor = text;
    while(*cursor)
    {
        const int remaining = static_cast<int>(std::strlen(cursor));
        int count = remaining;
        if(MeasureText(hdc, cursor, count) > availableWidth)
        {
            // Locate a fitting prefix without repeatedly measuring every
            // prefix of a long model path (quadratic glyph visits).
            int low = 0, high = remaining;
            while(low < high)
            {
                const int middle = low + (high - low + 1) / 2;
                if(MeasureText(hdc, cursor, middle) <= availableWidth)
                    low = middle;
                else
                    high = middle - 1;
            }
            count = std::max(1, low);
            for(int boundary = count; boundary > 0; --boundary)
            {
                if(IsBreakAfter(cursor[boundary - 1]))
                {
                    count = boundary;
                    break;
                }
            }
        }

        while(count > 1 && cursor[count - 1] == ' ')
            --count;
        DrawShadowed(hdc, x, y, cursor, count, color);
        y += lineAdvance;
        cursor += count;
        while(*cursor == ' ')
            ++cursor;
    }
    return y;
}

int DrawRenderDebugOverlay(HDC hdc, int x, int y, int width,
    const Priston::Render::RenderDiagnostics& diagnostics)
{
    if(!diagnostics.valid)
        return DrawRenderDebugText(hdc, x, y, width,
            "Renderer: waiting for a completed frame", RGB(220, 220, 220));

    char line[320] = {};
    if(std::isfinite(diagnostics.frameMs) && diagnostics.frameMs > 0.0)
    {
        std::snprintf(line, sizeof(line), "Frame: %.1f FPS | %.2f ms/frame",
            1000.0 / diagnostics.frameMs, diagnostics.frameMs);
    }
    else
    {
        std::snprintf(line, sizeof(line), "Frame: timing unavailable");
    }
    y = DrawRenderDebugText(hdc, x, y, width, line, RGB(255, 240, 180));

    std::snprintf(line, sizeof(line), "CPU submit: %.2f ms | Wait (GPU/display): %.2f ms | Present (CPU): %.2f ms",
        diagnostics.cpuSubmitMs, diagnostics.cpuWaitMs, diagnostics.presentMs);
    y = DrawRenderDebugText(hdc, x, y, width, line, RGB(255, 240, 180));

    const auto& gpu = diagnostics.gpu;
    if(gpu.enabled && gpu.available && gpu.sample.validPassMask)
    {
        using Priston::Render::GpuProfilePass;
        char total[32], world[32], post[32], ui[32], localShadow[32], occlusion[32], shadow[3][32];
        FormatGpu(total, sizeof(total), gpu.sample, GpuProfilePass::Frame);
        FormatGpu(world, sizeof(world), gpu.sample, GpuProfilePass::World);
        FormatGpu(post, sizeof(post), gpu.sample, GpuProfilePass::Post);
        FormatGpu(ui, sizeof(ui), gpu.sample, GpuProfilePass::Ui);
        FormatGpu(shadow[0], sizeof(shadow[0]), gpu.sample, GpuProfilePass::Shadow0);
        FormatGpu(shadow[1], sizeof(shadow[1]), gpu.sample, GpuProfilePass::Shadow1);
        FormatGpu(shadow[2], sizeof(shadow[2]), gpu.sample, GpuProfilePass::Shadow2);
        FormatGpu(localShadow, sizeof(localShadow), gpu.sample, GpuProfilePass::PointShadows);
        FormatGpu(occlusion, sizeof(occlusion), gpu.sample, GpuProfilePass::AmbientOcclusion);
        std::snprintf(line, sizeof(line), "GPU spans (ms): frame %s | world %s | post %s | UI %s",
            total, world, post, ui);
        y = DrawRenderDebugText(hdc, x, y, width, line, RGB(180, 230, 255));
        std::snprintf(line, sizeof(line), "GPU shadows (ms): %s / %s / %s | local %s | AO %s | sample age: %llu frames",
            shadow[0], shadow[1], shadow[2], localShadow, occlusion, static_cast<unsigned long long>(gpu.ageFrames));
        y = DrawRenderDebugText(hdc, x, y, width, line, RGB(180, 230, 255));
        char probe[32], localProbe[32], resolve[32], volumetric[32], focus[32], temporal[32], motion[32];
        char bloom[32], adaptation[32], composition[32], cameraDepth[32], sky[32];
        FormatGpu(probe, sizeof(probe), gpu.sample, GpuProfilePass::EnvironmentProbe);
        FormatGpu(localProbe, sizeof(localProbe), gpu.sample, GpuProfilePass::LocalProbe);
        FormatGpu(resolve, sizeof(resolve), gpu.sample, GpuProfilePass::Resolve);
        FormatGpu(volumetric, sizeof(volumetric), gpu.sample, GpuProfilePass::Volumetric);
        FormatGpu(focus, sizeof(focus), gpu.sample, GpuProfilePass::DepthOfField);
        FormatGpu(temporal, sizeof(temporal), gpu.sample, GpuProfilePass::Temporal);
        FormatGpu(motion, sizeof(motion), gpu.sample, GpuProfilePass::MotionBlur);
        FormatGpu(bloom, sizeof(bloom), gpu.sample, GpuProfilePass::Bloom);
        FormatGpu(adaptation, sizeof(adaptation), gpu.sample, GpuProfilePass::Adaptation);
        FormatGpu(composition, sizeof(composition), gpu.sample, GpuProfilePass::Composition);
        FormatGpu(cameraDepth, sizeof(cameraDepth), gpu.sample, GpuProfilePass::CameraDepth);
        FormatGpu(sky, sizeof(sky), gpu.sample, GpuProfilePass::Atmosphere);
        std::snprintf(line, sizeof(line), "GPU probes (ms): environment %s | local %s | camera depth %s | sky %s",
            probe, localProbe, cameraDepth, sky);
        y = DrawRenderDebugText(hdc, x, y, width, line, RGB(180, 230, 255));
        std::snprintf(line, sizeof(line),
            "GPU post (ms): resolve %s | volumetric %s | DOF %s | TAA %s | motion %s | bloom %s | adapt %s | compose %s",
            resolve, volumetric, focus, temporal, motion, bloom, adaptation, composition);
        y = DrawRenderDebugText(hdc, x, y, width, line, RGB(180, 230, 255));
    }
    else
    {
        y = DrawRenderDebugText(hdc, x, y, width,
            !gpu.enabled ? "GPU timing: off" : !gpu.available ? "GPU timing: unavailable" :
                "GPU timing: waiting for completed queries", RGB(180, 230, 255));
    }

    std::snprintf(line, sizeof(line), "World: %llu draws | %llu triangles | %llu shadow draws | %llu depth draws",
        static_cast<unsigned long long>(diagnostics.worldDraws),
        static_cast<unsigned long long>(diagnostics.triangles),
        static_cast<unsigned long long>(diagnostics.shadowDraws),
        static_cast<unsigned long long>(diagnostics.depthPrepassDraws));
    y = DrawRenderDebugText(hdc, x, y, width, line);

    std::snprintf(line, sizeof(line), "Cull: %llu tested | %llu rejected",
        static_cast<unsigned long long>(diagnostics.testedBatches),
        static_cast<unsigned long long>(diagnostics.rejectedBatches));
    y = DrawRenderDebugText(hdc, x, y, width, line);

    std::snprintf(line, sizeof(line), "Local shadows: %u candidates | %u valid maps | %u refreshed",
        diagnostics.pointShadowCandidates, diagnostics.pointShadowResidents, diagnostics.pointShadowUpdates);
    y = DrawRenderDebugText(hdc, x, y, width, line);

    char constantBytes[40] = {};
    std::snprintf(line, sizeof(line), "Actors: %llu submissions | %llu skinned draws | shadow cull %llu/%llu",
        static_cast<unsigned long long>(diagnostics.actorSubmissions),
        static_cast<unsigned long long>(diagnostics.skinnedDraws),
        static_cast<unsigned long long>(diagnostics.skinnedShadowRejected),
        static_cast<unsigned long long>(diagnostics.skinnedShadowTested));
    y = DrawRenderDebugText(hdc, x, y, width, line);
    if(diagnostics.actorTimingsValid)
    {
        std::snprintf(line, sizeof(line), "Actor CPU (last frame): prepare %.2f ms | capture %.2f ms",
            diagnostics.actorPrepareMs, diagnostics.actorCaptureMs);
        y = DrawRenderDebugText(hdc, x, y, width, line);
    }

    char paletteBytes[40] = {};
    char textureBytes[40] = {};
    FormatBytes(constantBytes, sizeof(constantBytes), diagnostics.constantBytes, "KiB", 1024.0);
    FormatBytes(paletteBytes, sizeof(paletteBytes), diagnostics.paletteBytes, "KiB", 1024.0);
    FormatBytes(textureBytes, sizeof(textureBytes), diagnostics.textureBytes, "MiB", 1024.0 * 1024.0);
    std::snprintf(line, sizeof(line), "Uploads: %llu constants (%s) | palette %s | image barriers %llu",
        static_cast<unsigned long long>(diagnostics.constantUpdates), constantBytes, paletteBytes,
        static_cast<unsigned long long>(diagnostics.imageBarriers));
    y = DrawRenderDebugText(hdc, x, y, width, line);

    std::snprintf(line, sizeof(line), "Texture cache: %s | %d x %d | MSAA x%u of x%u | text labels %llu (%llu rasterized, %llu deferred)",
        textureBytes, diagnostics.width, diagnostics.height, diagnostics.sampleCount, diagnostics.sampleLimit,
        static_cast<unsigned long long>(diagnostics.textLabelsCached),
        static_cast<unsigned long long>(diagnostics.textLabelsRasterized),
        static_cast<unsigned long long>(diagnostics.textLabelsDeferred));
    y = DrawRenderDebugText(hdc, x, y, width, line);
    if(diagnostics.videoMemoryValid && diagnostics.videoMemoryBudget)
    {
        char usage[40] = {}, budget[40] = {};
        FormatBytes(usage, sizeof(usage), diagnostics.videoMemoryUsage, "MiB", 1024.0 * 1024.0);
        FormatBytes(budget, sizeof(budget), diagnostics.videoMemoryBudget, "MiB", 1024.0 * 1024.0);
        std::snprintf(line, sizeof(line), "Video memory: %s of %s", usage, budget);
        y = DrawRenderDebugText(hdc, x, y, width, line);
    }
    char cap[40] = "off";
    if(diagnostics.frameRateLimit)
        std::snprintf(cap, sizeof(cap), "%u FPS", diagnostics.frameRateLimit);
    std::snprintf(line, sizeof(line), "VSync interval: %d | FPS cap: %s",
        diagnostics.swapInterval, cap);
    return DrawRenderDebugText(hdc, x, y, width, line);
}
}
