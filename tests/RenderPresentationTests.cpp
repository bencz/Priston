#include "render/backends/BackendTypes.h"
#include "RenderTestMain.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <vector>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
using Priston::Platform::NativeWindowHandle;

void Require(bool condition, const char *message)
{
    if(!condition) throw std::runtime_error(message);
}

// The host owns the window: it resizes the client area, then the swap chain follows.
void ResizeWindow(NativeWindowHandle window, int width, int height)
{
#if defined(_WIN32)
    Require(SetWindowPos(window, nullptr, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) != 0,
        "host window resize failed");
#else
    SDL_SetWindowSize(window, width, height);
#endif
}

void RequireClientSize(NativeWindowHandle window, int width, int height, const char *message)
{
#if defined(_WIN32)
    RECT rect{};
    Require(IsWindow(window) && GetClientRect(window, &rect) && rect.right == width && rect.bottom == height, message);
#else
    int actualWidth = 0, actualHeight = 0;
    SDL_GetWindowSize(window, &actualWidth, &actualHeight);
    Require(actualWidth == width && actualHeight == height, message);
#endif
}

// Clears the acquired back buffer and reads it back, top row first.
void RequireCleared(Priston::Render::ModernRenderBackend &backend, int width, int height,
    const std::array<float, 3> &color, const char *message)
{
    backend.Clear(color[0], color[1], color[2], 1.0f);
    std::vector<unsigned char> rgba;
    int readWidth = 0, readHeight = 0;
    Require(backend.ReadPresentation(rgba, readWidth, readHeight) && readWidth == width && readHeight == height,
        "back buffer readback lost the presentation size");
    for(const auto corner : {std::array<int, 2>{0, 0}, {width - 1, 0}, {0, height - 1}, {width - 1, height - 1}})
    {
        const unsigned char *pixel = rgba.data() + (static_cast<std::size_t>(corner[1]) * width + corner[0]) * 4;
        for(int channel = 0; channel < 3; ++channel)
            Require(color[channel] > 0.5f ? pixel[channel] > 250 : pixel[channel] < 5, message);
    }
}

void Run(NativeWindowHandle window)
{
    Priston::Render::ModernRenderBackend backend;
    Require(!backend.BeginFrame() && !backend.EndFrame(), "uninitialized device reported a presented frame");
    Require(!backend.Initialize(window, 0, 64, false), "empty presentation size accepted");
    for(bool vsync : {false, true})
    {
        ResizeWindow(window, 64, 64);
        Require(backend.Initialize(window, 64, 64, vsync), "presentation initialization failed");
        Require(backend.SwapInterval() == (vsync ? 1 : 0), "swap interval ignored the requested synchronization");
        int width = 64, height = 64;
        for(int pass = 0; pass < 4; ++pass)
        {
            if(pass == 2)
            {
                width = 96;
                height = 48;
                ResizeWindow(window, width, height);
                Require(backend.Resize(width, height), "swap chain resize failed");
                RequireClientSize(window, width, height, "renderer changed the host's client resize");
            }
            Require(backend.BeginFrame(), "back buffer was not acquired after presentation or resize");
            RequireCleared(backend, width, height, pass % 2 ? std::array<float, 3>{0, 0, 1} :
                std::array<float, 3>{1, 0, 0}, "back buffer clear color incorrect");
            Require(backend.EndFrame(), "presentation failure was not propagated");
        }
        // The game applies a VSync change from the graphics options live.
        backend.SetVSync(!vsync);
        Require(backend.SwapInterval() == (vsync ? 0 : 1), "live VSync change was not applied");
        for(int frame = 0; frame < 2; ++frame)
        {
            Require(backend.BeginFrame(), "frame after a live VSync change failed");
            RequireCleared(backend, width, height, {0, 1, 0}, "frame after a live VSync change lost its clear");
            Require(backend.EndFrame(), "presentation after a live VSync change failed");
        }
        Require(backend.Device()->ValidationErrors() == 0, "presentation emitted Vulkan validation errors");
        backend.Shutdown();
        Require(!backend.BeginFrame() && !backend.EndFrame(), "destroyed device accepted frame submission");
        RequireClientSize(window, width, height, "renderer teardown destroyed or resized the borrowed window");
        std::printf("presentation vsync=%d passed\n", vsync ? 1 : 0);
    }
}
} // namespace

int main()
{
    return RunRenderTest(L"Presentation contracts", 64, 64, Run);
}
