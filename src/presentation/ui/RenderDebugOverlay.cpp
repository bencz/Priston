#include "presentation/ui/RenderDebugOverlay.h"

#include "drawsub.h"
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

    std::snprintf(line, sizeof(line), "CPU submit: %.2f ms | Present (CPU): %.2f ms",
        diagnostics.cpuSubmitMs, diagnostics.presentMs);
    y = DrawRenderDebugText(hdc, x, y, width, line, RGB(255, 240, 180));

    std::snprintf(line, sizeof(line), "World: %llu draws | %llu triangles | %llu shadow draws",
        static_cast<unsigned long long>(diagnostics.worldDraws),
        static_cast<unsigned long long>(diagnostics.triangles),
        static_cast<unsigned long long>(diagnostics.shadowDraws));
    y = DrawRenderDebugText(hdc, x, y, width, line);

    std::snprintf(line, sizeof(line), "Cull: %llu tested | %llu rejected",
        static_cast<unsigned long long>(diagnostics.testedBatches),
        static_cast<unsigned long long>(diagnostics.rejectedBatches));
    y = DrawRenderDebugText(hdc, x, y, width, line);

    char constantBytes[40] = {};
    char paletteBytes[40] = {};
    char textureBytes[40] = {};
    FormatBytes(constantBytes, sizeof(constantBytes), diagnostics.constantBytes, "KiB", 1024.0);
    FormatBytes(paletteBytes, sizeof(paletteBytes), diagnostics.paletteBytes, "KiB", 1024.0);
    FormatBytes(textureBytes, sizeof(textureBytes), diagnostics.textureBytes, "MiB", 1024.0 * 1024.0);
    std::snprintf(line, sizeof(line), "Uploads: %llu constants (%s) | palette %s",
        static_cast<unsigned long long>(diagnostics.constantUpdates), constantBytes, paletteBytes);
    y = DrawRenderDebugText(hdc, x, y, width, line);

    std::snprintf(line, sizeof(line), "Texture cache: %s | %d x %d | MSAA x%u",
        textureBytes, diagnostics.width, diagnostics.height, diagnostics.sampleCount);
    y = DrawRenderDebugText(hdc, x, y, width, line);
    char cap[40] = "off";
    if(diagnostics.frameRateLimit)
        std::snprintf(cap, sizeof(cap), "%u FPS", diagnostics.frameRateLimit);
    std::snprintf(line, sizeof(line), "VSync interval: %d | FPS cap: %s",
        diagnostics.swapInterval, cap);
    return DrawRenderDebugText(hdc, x, y, width, line);
}
}
