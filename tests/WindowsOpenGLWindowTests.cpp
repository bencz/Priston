#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLHeaders.h"

#include <iostream>
#include <stdexcept>

namespace
{
void Require(bool condition, const char* message)
{
    if(!condition) throw std::runtime_error(message);
}
}

int main()
{
    HWND window = CreateWindowExW(0, L"STATIC", L"Native OpenGL host", WS_POPUP,
        0, 0, 128, 128, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if(!window) return 1;
    int result = 0;
    try
    {
        const auto videoBefore = SDL_WasInit(SDL_INIT_VIDEO);
        const auto hostProcedure = GetWindowLongPtrW(window, GWLP_WNDPROC);
        Priston::Render::OpenGLRenderBackend backend;
        for(bool vsync : {false, true})
        {
            Require(backend.Initialize(window, 128, 128, vsync), "Native HWND OpenGL initialization failed");
            Require(GetWindowLongPtrW(window, GWLP_WNDPROC) == hostProcedure,
                "OpenGL replaced the game's window/input procedure");
            Require(backend.BeginFrame(), "Native HWND BeginFrame failed");
            backend.Clear(1, 0, 0, 1);
            unsigned char pixel[4]{};
            glReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            Require(pixel[0] > 250 && pixel[1] < 5 && pixel[2] < 5, "Native HWND framebuffer color failed");
            Require(backend.EndFrame(), "Native HWND presentation failed");
            Require(SetWindowPos(window, nullptr, 0, 0, 192, 96, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) != 0,
                "Native HWND resize failed");
            RECT rect{};
            Require(GetClientRect(window, &rect) && rect.right == 192 && rect.bottom == 96,
                "OpenGL wrapper changed the host's client resize");
            Require(backend.Resize(192, 96) && backend.BeginFrame(), "Native HWND viewport resize failed");
            backend.Clear(0, 0, 1, 1);
            glReadPixels(180, 80, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            Require(pixel[0] < 5 && pixel[1] < 5 && pixel[2] > 250, "Resized native framebuffer color failed");
            Require(backend.EndFrame(), "Resized native HWND presentation failed");
            backend.Shutdown();
            Require(IsWindow(window) && SDL_WasInit(SDL_INIT_VIDEO) == videoBefore,
                "OpenGL destroyed borrowed HWND or leaked its SDL video reference");
            Require(GetWindowLongPtrW(window, GWLP_WNDPROC) == hostProcedure &&
                GetClientRect(window, &rect) && rect.right == 192 && rect.bottom == 96,
                "OpenGL teardown changed the host's procedure or size");
            Require(!backend.BeginFrame() && !backend.EndFrame(), "Closed native window backend accepted work");
        }
    }
    catch(const std::exception& error) { std::cerr << error.what() << '\n'; result = 1; }
    DestroyWindow(window);
    return result;
}
