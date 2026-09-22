#pragma once

#include "platform/Window.h"
#if defined(_WIN32) && defined(PRISTON_RENDER_OPENGL)
#include <SDL_syswm.h>
#include <stdexcept>
inline HWND NativeTestWindow(SDL_Window* window)
{
    SDL_SysWMinfo info{};
    SDL_VERSION(&info.version);
    if(!SDL_GetWindowWMInfo(window, &info) || info.subsystem != SDL_SYSWM_WINDOWS)
        throw std::runtime_error("SDL fixture has no Win32 window");
    return info.info.win.window;
}
#else
inline Priston::Platform::NativeWindowHandle NativeTestWindow(Priston::Platform::NativeWindowHandle window)
{
    return window;
}
#endif
