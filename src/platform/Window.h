#pragma once

#include <chrono>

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
// Current refresh rate of the display showing the window; 60 when unknown.
unsigned int DisplayRefreshRate(NativeWindowHandle window);
// Returns once a window message is waiting for this thread or deadline passes, whichever comes first, precise to well
// under a millisecond where the system allows (the server's loop waits for its next tick this way).
void WaitMessageUntil(std::chrono::steady_clock::time_point deadline);
}
