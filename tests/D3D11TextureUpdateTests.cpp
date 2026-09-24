#include "render/backends/d3d11/D3D11UiTextureCache.h"
#include "render/backends/d3d11/D3D11TextureCache.h"
#include <wrl/client.h>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }
DWORD dwPlayTime = 0;

namespace
{
using Microsoft::WRL::ComPtr;
using namespace Priston::Render;
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}

ComPtr<ID3D11Texture2D> Capture(ID3D11Device* device, ID3D11DeviceContext* context, const UiTexture& texture)
{
    ComPtr<ID3D11Resource> resource;
    texture.srv->GetResource(&resource);
    ComPtr<ID3D11Texture2D> source;
    Require(SUCCEEDED(resource.As(&source)), "texture resource missing");
    D3D11_TEXTURE2D_DESC desc{};
    source->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.BindFlags = 0;
    ComPtr<ID3D11Texture2D> copy;
    Require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &copy)), "readback allocation failed");
    context->CopyResource(copy.Get(), source.Get());
    return copy;
}

void CheckPixels(ID3D11DeviceContext* context, ID3D11Texture2D* copy,
    const std::vector<unsigned char>& expected, int width, int height)
{
    D3D11_MAPPED_SUBRESOURCE mapped{};
    Require(SUCCEEDED(context->Map(copy, 0, D3D11_MAP_READ, 0, &mapped)), "readback map failed");
    bool correct = true;
    for(int y = 0; y < height; ++y)
        correct &= std::memcmp(static_cast<unsigned char*>(mapped.pData) + y * mapped.RowPitch,
            expected.data() + y * width * 4, width * 4) == 0;
    context->Unmap(copy, 0);
    Require(correct, "updated pixels/alpha or row pitch incorrect");
}

void TestUpdates(ID3D11Device* device, ID3D11DeviceContext* context)
{
    D3D11UiTextureCache cache;
    std::vector<unsigned char> first(65 * 13 * 4), second(first.size());
    for(size_t i = 0; i < first.size(); ++i) { first[i] = i % 251; second[i] = 255 - first[i]; }
    auto* texture = const_cast<UiTexture*>(cache.CreateFromRgba(device, "mutable", first.data(), 65, 13));
    Require(texture && texture->dynamicTexture, "mutable upload is not dynamic");
    ComPtr<ID3D11ShaderResourceView> originalView = texture->srv;
    ComPtr<ID3D11Texture2D> originalResource = texture->dynamicTexture;
    auto oldPixels = Capture(device, context, *texture);
    Require(cache.UpdateFromRgba(device, context, texture, second.data(), 65, 13), "same-size update failed");
    Require(texture->srv == originalView.Get() && texture->dynamicTexture == originalResource.Get(),
        "same-size update recreated the texture or SRV");
    auto newPixels = Capture(device, context, *texture);
    CheckPixels(context, oldPixels.Get(), first, 65, 13);
    CheckPixels(context, newPixels.Get(), second, 65, 13);
    Require(!cache.UpdateFromRgba(device, context, texture, nullptr, 65, 13), "invalid update accepted");
    Require(texture->srv == originalView.Get(), "failed update replaced the resource");
    for(const auto size : {std::array<int, 2>{131, 17}, std::array<int, 2>{3, 2}})
    {
        std::vector<unsigned char> pixels(size[0] * size[1] * 4, 73);
        Require(cache.UpdateFromRgba(device, context, texture, pixels.data(), size[0], size[1]), "resize failed");
        Require(texture->width == size[0] && texture->height == size[1], "resize dimensions incorrect");
        CheckPixels(context, Capture(device, context, *texture).Get(), pixels, size[0], size[1]);
    }
    cache.Clear();
    cache.Clear();
}

void TestResidentBytes(ID3D11Device* device, ID3D11DeviceContext* context)
{
    const auto path = std::filesystem::temp_directory_path() /
        ("priston-cache-" + std::to_string(GetCurrentProcessId()) + ".bmp");
    struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code e; std::filesystem::remove(path, e); } } cleanup{path};
    const std::array<unsigned char, 70> bmp = {
        'B','M',70,0,0,0,0,0,0,0,54,0,0,0,40,0,0,0,2,0,0,0,2,0,0,0,
        1,0,32,0,0,0,0,0,16,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,255,255,0,255,0,255,255,255,255,0,0,255,255,255};
    { std::ofstream file(path, std::ios::binary); file.write(reinterpret_cast<const char*>(bmp.data()), bmp.size()); }
    Priston::Render::TextureReference legacy{};
    std::strncpy(legacy.Name, path.string().c_str(), sizeof(legacy.Name)-1);
    D3D11TextureCache cache;
    int owner = 1, other = 2;
    Require(cache.ResidentBytes() == 0, "empty cache is not zero");
    auto* view = cache.Load(device, context, &legacy, &owner);
    Require(view && cache.ResidentBytes() == 20, "loaded mip total incorrect");
    for(int i=0;i<1000;++i) Require(cache.ResidentBytes() == 20, "repeated query changed total");
    Require(cache.Load(device, context, &legacy, &other) == view, "cache hit failed");
    cache.ReleaseOwner(&owner);
    Require(cache.ResidentBytes() == 20, "shared owner eviction removed bytes");
    auto pin = cache.Pin(view);
    cache.ReleaseOwner(&other);
    Require(pin && cache.ResidentBytes() == 0, "eviction did not invalidate total");
    Require(cache.Load(device, context, &legacy, &owner) && cache.ResidentBytes() == 20, "reload total incorrect");
    cache.Clear();
    Require(cache.ResidentBytes() == 0, "clear did not reset total");
}

void Benchmark(ID3D11Device* device, ID3D11DeviceContext* context)
{
    const int width=256, height=32;
    std::vector<unsigned char> pixels(width*height*4, 173);
    D3D11UiTextureCache cache;
    auto* texture=const_cast<UiTexture*>(cache.CreateFromRgba(device,"benchmark",pixels.data(),width,height));
    Require(texture != nullptr, "benchmark upload failed");
    for(int sample=0;sample<6;++sample)
        for(int dynamic=0;dynamic<2;++dynamic)
        {
            auto start=std::chrono::steady_clock::now();
            for(int i=0;i<4000;++i)
            {
                if(dynamic) Require(cache.UpdateFromRgba(device,context,texture,pixels.data(),width,height),"update failed");
                else
                {
                    D3D11_TEXTURE2D_DESC desc{};
                    desc.Width=width;desc.Height=height;desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
                    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
                    D3D11_SUBRESOURCE_DATA data{pixels.data(),width*4,0};
                    ComPtr<ID3D11Texture2D> resource;ComPtr<ID3D11ShaderResourceView> view;
                    Require(SUCCEEDED(device->CreateTexture2D(&desc,&data,&resource)),"old upload failed");
                    Require(SUCCEEDED(device->CreateShaderResourceView(resource.Get(),nullptr,&view)),"old view failed");
                }
            }
            const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/4000;
            std::printf("sample=%d mode=%s us_per_update=%.3f\n",sample,dynamic?"reuse":"recreate",us);
        }
    cache.Clear();
}
}

int main(int argc, char** argv)
{
    try
    {
        const bool benchmark=argc>1 && std::strcmp(argv[1],"--benchmark")==0;
        ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;
        Require(SUCCEEDED(D3D11CreateDevice(nullptr,benchmark?D3D_DRIVER_TYPE_HARDWARE:D3D_DRIVER_TYPE_WARP,
            nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context)),"D3D11 device failed");
        TestUpdates(device.Get(),context.Get());
        TestResidentBytes(device.Get(),context.Get());
        if(benchmark) Benchmark(device.Get(),context.Get());
    }
    catch(const std::exception& error) { std::fprintf(stderr,"%s\n",error.what());return 1; }
}
