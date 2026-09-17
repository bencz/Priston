#include "compat/render/GameRenderDevice.h"

#include <cstdio>
#include <stdexcept>
#include <cstring>
#include <vector>

#ifdef PRISTON_RENDER_D3D11
#include "render/backends/d3d11/D3D11UiRenderer.h"
#include <wrl/client.h>
#endif

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }
int smPlayWindowMessage() { return 0; }
DWORD dwPlayTime = 0;

namespace
{
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}

constexpr int width = 240, height = 60;

#ifdef PRISTON_RENDER_D3D11
void CheckD3D11(const unsigned char* pixels)
{
    using Microsoft::WRL::ComPtr;
    using namespace Priston::Render;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    Require(SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
        nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context)), "D3D11 WARP device failed");
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> target, readback;
    ComPtr<ID3D11RenderTargetView> view;
    Require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &target)), "render target failed");
    Require(SUCCEEDED(device->CreateRenderTargetView(target.Get(), nullptr, &view)), "target view failed");
    desc.BindFlags = 0;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    Require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &readback)), "readback texture failed");
    context->OMSetRenderTargets(1, view.GetAddressOf(), nullptr);
    const float clear[] = {0.25f, 0.5f, 0.75f, 1};
    context->ClearRenderTargetView(view.Get(), clear);
    D3D11UiTextureCache textures;
    const auto* texture = textures.CreateFromRgba(device.Get(), "gdi-test", pixels, width, height);
    Require(texture != nullptr, "GDI texture upload failed");
    D3D11UiRenderer renderer;
    Require(renderer.Initialize(device.Get()), "UI renderer initialization failed");
    renderer.Begin(context.Get(), width, height);
    renderer.DrawQuad({0, 0, float(width), float(height)}, 0, 0, 1, 1, 0xffffffffu, texture);
    renderer.End(context.Get());
    context->CopyResource(readback.Get(), target.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    Require(SUCCEEDED(context->Map(readback.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "readback failed");
    bool correct = true;
    for(int y = 0; y < height; ++y)
        for(int x = 0; x < width; ++x)
        {
            const auto* input = pixels + (y * width + x) * 4;
            const auto* output = static_cast<const unsigned char*>(mapped.pData) + y * mapped.RowPitch + x * 4;
            for(int c = 0; c < 3; ++c)
            {
                const int expected = input[3] ? input[c] : int(clear[c] * 255 + 0.5f);
                correct = correct && std::abs(int(output[c]) - expected) <= 1;
            }
        }
    context->Unmap(readback.Get(), 0);
    Require(correct, "D3D11 text or transparent background rendered incorrectly");
}
#endif

void DrawLabel(GameSurface& surface, COLORREF color, bool drawText)
{
    HDC dc = nullptr;
    Require(surface.GetDC(&dc) == S_OK, "GetDC failed");
    HFONT font = CreateFontA(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH, "Comic Sans MS");
    Require(font != nullptr, "CreateFont failed");
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    const char* text = "Priston Tale 123";
    if(drawText)
    {
        RECT bounds{8, 8, width, height};
        Require(DrawTextA(dc, text, -1, &bounds, DT_LEFT | DT_TOP | DT_SINGLELINE) > 0, "DrawText failed");
    }
    else
        Require(TextOutA(dc, 8, 8, text, static_cast<int>(std::strlen(text))) != FALSE, "TextOut failed");
    SelectObject(dc, oldFont);
    DeleteObject(font);
    Require(surface.ReleaseDC(dc) == S_OK, "ReleaseDC failed");
}

void CheckText(COLORREF color, bool drawText)
{
    GameSurface surface(GameSurface::Kind::Dynamic, width, height);
    DrawLabel(surface, color, drawText);
    DDSURFACEDESC2 desc{};
    Require(surface.GetSurfaceDesc(&desc) == S_OK, "surface read failed");
    const auto* pixels = static_cast<const unsigned char*>(desc.lpSurface);
    int covered = 0;
    for(int y = 0; y < height; ++y)
        for(int x = 0; x < width; ++x)
        {
            const auto* p = pixels + y * desc.lPitch + x * 4;
            if(p[3]) ++covered;
            if(x < 8 || y < 8 || y >= 30)
                Require(p[3] == 0, "GDI text made the untouched background opaque");
        }
    Require(covered > 50, "GDI text has no visible alpha coverage");
#ifdef PRISTON_RENDER_D3D11
    CheckD3D11(pixels);
#endif
}

void CheckSurfaceLifetime()
{
    GameSurface screen(GameSurface::Kind::BackBuffer, width, height);
    DrawLabel(screen, RGB(255, 255, 255), false);
    HDC dc = nullptr;
    Require(screen.GetDC(&dc) == S_OK && screen.ReleaseDC(dc) == S_OK, "empty screen DC failed");
    DDSURFACEDESC2 desc{};
    Require(screen.GetSurfaceDesc(&desc) == S_OK, "screen read failed");
    const auto* pixels = static_cast<const unsigned char*>(desc.lpSurface);
    for(int i = 0; i < width * height; ++i)
        Require(pixels[i * 4 + 3] == 0, "old screen text left a trail");

    GameSurface dynamic(GameSurface::Kind::Dynamic, width, height);
    Require(dynamic.GetSurfaceDesc(&desc) == S_OK, "dynamic read failed");
    auto* writable = static_cast<unsigned char*>(desc.lpSurface);
    writable[0] = 23; writable[1] = 47; writable[2] = 89; writable[3] = 128;
    const std::vector<unsigned char> before(writable, writable + width * height * 4);
    Require(dynamic.GetDC(&dc) == S_OK && dynamic.ReleaseDC(dc) == S_OK, "empty dynamic DC failed");
    Require(std::memcmp(before.data(), writable, before.size()) == 0,
        "untouched dynamic pixels lost their original color or alpha");
}
}

int main()
{
    try
    {
        for(bool drawText : {false, true})
        {
            CheckText(RGB(255, 255, 255), drawText);
            CheckText(RGB(220, 60, 30), drawText);
            CheckText(RGB(0, 0, 0), drawText);
        }
        CheckSurfaceLifetime();
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
