#include "render/scene/RenderSystem.h"
#include "client/drawsub.h"

#include <array>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace
{
void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}
struct ReleaseCom
{
    template<class T> void operator()(T* value) const { if (value) value->Release(); }
};
std::array<unsigned char, 4> Pixel(Priston::Render::D3D11RenderBackend& backend, int x = 32, int y = 32)
{
    ID3D11Resource* resource = nullptr;
    backend.BackBufferView()->GetResource(&resource);
    std::unique_ptr<ID3D11Resource, ReleaseCom> source(resource);
    D3D11_TEXTURE2D_DESC desc{};
    // This RTV is created from the backend's single-sample swap-chain texture.
    static_cast<ID3D11Texture2D*>(resource)->GetDesc(&desc);
    Require(desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM, "Unexpected backbuffer pixel format");
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = desc.MiscFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ID3D11Texture2D* raw = nullptr;
    Require(SUCCEEDED(backend.Device()->CreateTexture2D(&desc, nullptr, &raw)), "Readback texture failed");
    std::unique_ptr<ID3D11Texture2D, ReleaseCom> staging(raw);
    backend.Context()->CopyResource(raw, resource);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    Require(SUCCEEDED(backend.Context()->Map(raw, 0, D3D11_MAP_READ, 0, &mapped)), "Readback mapping failed");
    const auto* pixel = static_cast<const unsigned char*>(mapped.pData) + y * mapped.RowPitch + x * 4;
    const std::array<unsigned char, 4> result{pixel[0], pixel[1], pixel[2], pixel[3]};
    backend.Context()->Unmap(raw, 0);
    return result;
}
void OriginalUi(HWND window)
{
    Priston::Render::D3D11RenderBackend backend;
    Require(backend.Initialize(window, 64, 64, false), "UI backend failed");
    Priston::Render::D3D11UiRenderer ui;
    Require(ui.Initialize(backend.Device()), "UI shaders failed");
    Require(backend.BeginFrame(), "UI frame failed");
    backend.Clear(0, 0, 0, 1);
    Priston::Client::UiFrame frame;
    frame.width = frame.height = 64;
    dsBeginUiFrame(frame);
    Require(dsDrawColorBox(0xFFFF0000u, 200, 200, 400, 400), "Original client draw rejected");
    ui.Begin(backend.Context(), 64, 64);
    for (const auto& draw : frame.drawList.commands)
        ui.DrawQuad(draw.dst, draw.u0, draw.v0, draw.u1, draw.v1, draw.color, nullptr, draw.additive);
    ui.End(backend.Context());
    dsEndUiFrame();
    auto pixel = Pixel(backend);
    Require(pixel[0] > 240 && pixel[1] < 5 && pixel[2] < 5, "Original UI tint produced the wrong pixel");
    pixel = Pixel(backend, 8, 8);
    Require(pixel[0] < 5 && pixel[1] < 5 && pixel[2] < 5, "scaled UI rectangle covered pixels outside its bounds");
    ui.Begin(backend.Context(), 64, 64);
    ui.DrawQuad({0, 0, 64, 64}, 0, 0, 1, 1, 0xFF202020u, nullptr, 0.25f);
    ui.End(backend.Context());
    pixel = Pixel(backend);
    Require(pixel[0] >= 94 && pixel[0] <= 97 && pixel[0] == pixel[1] && pixel[1] == pixel[2],
            "UI additive brightness was lost in the shader/vertex layout");
}
}

int main()
{
    HWND window = CreateWindowExW(0, L"STATIC", L"Priston D3D11 regression", WS_OVERLAPPEDWINDOW,
        0, 0, 64, 64, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!window)
    {
        std::cout << "No native Windows window available\n";
        return 77;
    }
    int result = 0;
    {
        Priston::Render::ModernRenderSystem renderer;
        if (!renderer.Initialize(window, 64, 64, false))
        {
            std::cout << "D3D11 initialization failed; see Priston.log\n";
            result = 1;
        }
        else
        {
            const float color[4] = {0.1f, 0.2f, 0.3f, 1.0f};
            if (!renderer.BeginFrame(64, 64, color))
            {
                result = 1;
            }
            else
            {
                renderer.EndFrame(64, 64);
            }
        }
        renderer.Shutdown();
    }
    if (!result)
    {
        try { OriginalUi(window); std::cout << "D3D11 shaders, original UI tint and additive pixel readback passed\n"; }
        catch (const std::exception& error) { std::cerr << error.what() << '\n'; result = 1; }
    }
    DestroyWindow(window);
    return result;
}
