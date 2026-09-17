#pragma once

#include "platform/Platform.h"
#if !defined(_WIN32)
#include "platform/win32_compat/windows.h"
#endif

namespace Priston::Render
{
struct RenderDiagnostics;
}

namespace Priston::Presentation
{
// Draws one shadowed, measured line sequence and returns the first free Y
// coordinate. Long values wrap instead of being clipped by the debug panel.
int DrawRenderDebugText(HDC hdc, int x, int y, int width, const char* text,
    COLORREF color = RGB(255, 255, 255));

// Renders completed-frame renderer diagnostics. Timing labels are explicitly
// CPU-side; GPU timing is not collected by this overlay.
int DrawRenderDebugOverlay(HDC hdc, int x, int y, int width,
    const Priston::Render::RenderDiagnostics& diagnostics);
}
