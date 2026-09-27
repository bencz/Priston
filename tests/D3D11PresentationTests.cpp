#include "render/backends/d3d11/D3D11RenderBackend.h"
#include <cstdio>
#include <stdexcept>

namespace
{
void Require(bool ok, const char* message)
{
    if(!ok) throw std::runtime_error(message);
}
}

int main()
{
    const auto window = CreateWindowExW(0, L"STATIC", L"Presentation contracts",
        WS_OVERLAPPEDWINDOW, 0, 0, 1920, 1080, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if(!window) return 77;
    int result = 0;
    try
    {
        Priston::Render::D3D11RenderBackend backend;
        Require(!backend.BeginFrame() && !backend.EndFrame(), "Uninitialized device reported a presented frame");
        for(bool vsync : {false, true})
        {
            Require(backend.Initialize(window, 1920, 1080, vsync), "Presentation initialization failed");
            Require(!backend.AllowsTearing() || backend.UsesFlipPresentation(),
                    "Tearing advertised without a flip swap chain");
            Require(vsync || !backend.UsesFlipPresentation() || backend.AllowsTearing(),
                    "Unsynchronized flip selected without tearing support");
            Require(!vsync || (backend.UsesFlipPresentation() && backend.WaitsForFrameLatency()),
                    "Synchronized presentation lacks the flip model or its latency bound");
            std::printf("presentation 1920x1080 vsync=%d flip=%d tearing=%d\n",
                        vsync, backend.UsesFlipPresentation(), backend.AllowsTearing());
            for(int pass = 0; pass < 4; ++pass)
            {
                if(pass == 2)
                    Require(backend.Resize(2560, 1440), "Resize lost swap-chain flags or retained backbuffer");
                Require(backend.BeginFrame(), "Backbuffer was not rebound after flip/resize");
                backend.Clear(0.2f, 0.4f, 0.6f, 1);
                Require(backend.EndFrame(), "Presentation failure was not propagated");
                Require(SUCCEEDED(backend.LastPresentResult()) && !backend.DeviceLost(),
                        "Present rejected synchronization/tearing policy");
            }
            backend.Shutdown();
            Require(!backend.BeginFrame() && !backend.EndFrame(), "Destroyed device accepted frame submission");
            Require(!backend.DeviceLost() && !backend.UsesFlipPresentation() && !backend.AllowsTearing(),
                    "Shutdown retained device-generation flags");
        }
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        result = 1;
    }
    DestroyWindow(window);
    return result;
}
