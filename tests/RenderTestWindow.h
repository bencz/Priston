#pragma once

#include "platform/Window.h"
#if !defined(_WIN32)
#include <SDL.h>
#endif

// A borderless window whose client area is width x height: the Vulkan swap
// chain takes the window's client size. Tests keep it hidden; measurements show
// it, since a Vulkan swap chain presenting to a hidden window can wait for each
// frame's GPU work in vkQueuePresentKHR and serialize the CPU with the GPU.
// Null when the platform has no window system.
inline Priston::Platform::NativeWindowHandle CreateRenderTestWindow(const wchar_t *title, int width, int height,
    bool visible = false)
{
#if defined(_WIN32)
    return CreateWindowExW(0, L"STATIC", title, WS_POPUP | (visible ? WS_VISIBLE : 0), 0, 0, width, height, nullptr,
        nullptr, GetModuleHandleW(nullptr), nullptr);
#else
    (void)title;
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO) != 0)
        return nullptr;
    SDL_Window *window = SDL_CreateWindow("Render test", 0, 0, width, height,
        SDL_WINDOW_VULKAN | (visible ? SDL_WINDOW_SHOWN : SDL_WINDOW_HIDDEN));
    if(!window)
        SDL_Quit();
    return window;
#endif
}

inline void DestroyRenderTestWindow(Priston::Platform::NativeWindowHandle window)
{
#if defined(_WIN32)
    DestroyWindow(window);
#else
    SDL_DestroyWindow(window);
    SDL_Quit();
#endif
}
