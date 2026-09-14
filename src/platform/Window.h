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

// Let SDL service the native window system without consuming application
// events. Long, synchronous legacy asset loads use this to answer compositor
// liveness requests; PeekMessage remains the sole owner of game event routing.
void PumpNativeWindowEvents();
#endif
}
