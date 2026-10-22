#pragma once

#if defined(_WIN32) && !defined(PRISTON_RENDER_OPENGL)
#include "platform/Window.h"

// A hidden borderless window whose client area is width x height: the Vulkan
// swap chain takes the window's client size.
inline HWND CreateRenderTestWindow(const wchar_t *title, int width, int height)
{
    return CreateWindowExW(0, L"STATIC", title, WS_POPUP, 0, 0, width, height, nullptr, nullptr,
        GetModuleHandleW(nullptr), nullptr);
}
#endif
