#pragma once

#if defined(_WIN32) && !defined(PRISTON_RENDER_OPENGL)
#include "platform/Window.h"

// A borderless window whose client area is width x height: the Vulkan swap
// chain takes the window's client size. Tests keep it hidden; measurements show
// it, since a Vulkan swap chain presenting to a hidden window can wait for each
// frame's GPU work in vkQueuePresentKHR and serialize the CPU with the GPU.
inline HWND CreateRenderTestWindow(const wchar_t *title, int width, int height, bool visible = false)
{
    return CreateWindowExW(0, L"STATIC", title, WS_POPUP | (visible ? WS_VISIBLE : 0), 0, 0, width, height, nullptr,
        nullptr, GetModuleHandleW(nullptr), nullptr);
}
#endif
