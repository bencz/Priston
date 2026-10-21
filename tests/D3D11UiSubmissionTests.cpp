#include "render/backends/d3d11/D3D11RenderBackend.h"
#include "render/backends/d3d11/D3D11UiRenderer.h"
#include "ItemImageAlphaChecks.h"
#include <array>
#include <chrono>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }
DWORD dwPlayTime = 0;
int smPlayWindowMessage() { return 0; }

namespace
{
void Require(bool condition, const char* message)
{
    if(!condition) throw std::runtime_error(message);
}
struct ReleaseCom
{
    template<class T> void operator()(T* value) const { if (value) value->Release(); }
};
std::vector<unsigned char> Pixels(Priston::Render::D3D11RenderBackend& backend)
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
    std::vector<unsigned char> result(desc.Width * desc.Height * 4);
    for(unsigned y = 0; y < desc.Height; ++y)
        std::memcpy(result.data() + y*desc.Width*4,
            static_cast<const unsigned char*>(mapped.pData) + y*mapped.RowPitch, desc.Width*4);
    backend.Context()->Unmap(raw, 0);
    return result;
}
std::array<unsigned char, 4> Pixel(Priston::Render::D3D11RenderBackend& backend, int x = 32, int y = 32)
{
    const auto pixels = Pixels(backend);
    const auto* p = pixels.data() + (y*64+x)*4;
    return {p[0],p[1],p[2],p[3]};
}
void UiConstantTransitions(HWND window, bool benchmark, const char* itemDirectory)
{
    using namespace Priston::Render;
    D3D11RenderBackend backend;
    Require(backend.Initialize(window, 64, 64, false), "UI constant backend failed");
    D3D11UiRenderer ui;
    Require(ui.Initialize(backend.Device()), "UI constant renderer failed");
    D3D11UiTextureCache textures;
    const unsigned char white[] = {255,255,255,255}, green[] = {0,255,0,255}, half[] = {255,255,255,128};
    const auto* first = textures.CreateFromRgba(backend.Device(), "white", white, 1, 1);
    const auto* second = textures.CreateFromRgba(backend.Device(), "green", green, 1, 1);
    const auto* translucent = textures.CreateFromRgba(backend.Device(), "half", half, 1, 1);
    Require(first && second && translucent, "UI fixture texture failed");
    Require(backend.BeginFrame(), "UI constant frame failed");
    backend.Clear(0, 0, 0, 1);
    ui.Begin(backend.Context(), 64, 64);
    ui.SetBlendMode(UiBlendMode::Opaque);
    ui.SetAlphaRef(0.75f);
    ui.DrawQuad({0,0,16,64}, 0,0,1,1, 0xff0000ffu, translucent);
    ui.SetAlphaRef(0.25f); // Flush the discarded batch using its old threshold.
    ui.DrawQuad({16,0,16,64}, 0,0,1,1, 0xff0000ffu, translucent);
    ui.SetAlphaRef(0.75f);
    ui.DrawQuad({32,0,16,64}, 0,0,1,1, 0xff00ff00u, translucent);
    ui.SetAlphaRef(0);
    ui.DrawQuad({48,0,16,64}, 0,0,1,1, 0xffff0000u, nullptr);
    ui.End(backend.Context());
    Require(Pixel(backend,8)[0] == 0 && Pixel(backend,24)[0] == 255 &&
        Pixel(backend,40)[1] == 0 && Pixel(backend,56)[2] == 255,
        "alpha threshold or textured/solid transition changed pixels");

    // A different SRV with the same constants must still be bound for each draw.
    ui.Begin(backend.Context(), 64, 64);
    ui.SetBlendMode(UiBlendMode::Opaque);
    ui.DrawQuad({0,0,32,64}, 0,0,1,1, 0xff0000ffu, first);
    ui.DrawQuad({32,0,32,64}, 0,0,1,1, 0xffffffffu, second);
    ui.End(backend.Context());
    Require(Pixel(backend,16)[0] == 255 && Pixel(backend,48)[1] == 255,
        "same-constant texture switch lost its resource binding");

    for(int size : {32,64})
    {
        backend.Clear(0,0,0,1);
        ui.Begin(backend.Context(),size,size);
        ui.DrawQuad({0,0,16,float(size)},0,0,1,1,0xffffffffu,nullptr);
        ui.End(backend.Context());
        Require(Pixel(backend,12,12)[0] == 255 && Pixel(backend,24,12)[0] == 0,
            "viewport change reused a stale projection");
    }

    backend.Context()->ClearState();
    Require(backend.BeginFrame(), "frame after external state change failed");
    backend.Clear(0,0,0,1);
    ui.Begin(backend.Context(),64,64);
    ui.DrawQuad({0,0,64,64},0,0,1,1,0xffffffffu,nullptr);
    ui.End(backend.Context());
    Require(Pixel(backend)[0] == 255, "UI pass did not restore its bindings");
    Require(ui.Initialize(backend.Device()), "UI reinitialize failed");
    backend.Clear(0,0,0,1);
    ui.Begin(backend.Context(),64,64);
    ui.DrawQuad({0,0,64,64},0,0,1,1,0xffffffffu,nullptr);
    ui.End(backend.Context());
    Require(Pixel(backend)[0] == 255, "recreated buffer retained stale cache validity");

    if(benchmark)
        for(int sample = 0; sample < 7; ++sample)
        {
            double elapsed = 0;
            for(int group = 0; group < 128; ++group)
            {
                const auto start = std::chrono::steady_clock::now();
                ui.Begin(backend.Context(),64,64);
                for(int batch = 0; batch < 512; ++batch)
                    ui.DrawQuad({0,0,1,1},0,0,1,1,0xffffffffu,batch % 2 ? first : second);
                ui.End(backend.Context());
                elapsed += std::chrono::duration<double,std::micro>(
                    std::chrono::steady_clock::now()-start).count();
                Pixel(backend,0,0); // Drain outside the timed submission work.
            }
            std::cout << "sample=" << sample << " us_per_batch=" << elapsed / 65536 << '\n';
        }
    textures.Clear();
    if(itemDirectory) CheckItemImageAlpha(backend, ui, itemDirectory, [&] { return Pixels(backend); });
}
}

int main(int argc, char** argv)
{
    TakeRenderEvidenceArgument(argc, argv);
    HWND window = CreateWindowExW(0, L"STATIC", L"Priston UI submission regression", WS_OVERLAPPEDWINDOW,
        0, 0, 64, 64, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if(!window) return 77;
    int result = 0;
    try { UiConstantTransitions(window, argc == 2 && std::string(argv[1]) == "--benchmark",
        argc == 3 && std::string(argv[1]) == "--item-alpha" ? argv[2] : nullptr); }
    catch(const std::exception& error) { std::cerr << error.what() << '\n'; result = 1; }
    DestroyWindow(window);
    return result;
}
