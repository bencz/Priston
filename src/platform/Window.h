#pragma once

#if defined(_WIN32)
#include <windows.h>
#else
struct SDL_Window;
#endif

namespace Priston::Platform
{
#if defined(_WIN32)
using NativeWindowHandle = HWND;
#else
using NativeWindowHandle = SDL_Window*;
#endif
}

