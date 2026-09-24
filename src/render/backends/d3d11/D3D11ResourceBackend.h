#pragma once

#include "render/backends/d3d11/D3D11Mesh.h"
#include "render/backends/d3d11/D3D11SkinnedGeometry.h"
#include "render/backends/d3d11/D3D11TextureCache.h"

namespace Priston::Render
{
struct D3D11ResourceBackend
{
    using Device = ID3D11Device;
    using Context = ID3D11DeviceContext;
    using Mesh = D3D11Mesh;
    using SkinnedGeometry = D3D11SkinnedGeometry;
    using TextureCache = D3D11TextureCache;
    using TextureHandle = ID3D11ShaderResourceView *;
    using BufferHandle = ID3D11Buffer *;
    static constexpr const char *Name = "D3D11";
    static constexpr std::size_t StageUploadBudget = 0; // 0 completes all uploads.
    static TextureHandle LoadTexture(Device *device, Context *context, TextureCache *cache,
                                     const Priston::Render::TextureReference *texture, const void *owner)
    {
        return cache->Load(device, context, texture, owner);
    }
    static std::shared_ptr<SkinnedGeometry> UploadSkinned(Device *device, const std::vector<SkinnedVertex> &vertices,
                                                          const std::vector<unsigned int> &indices);
};
} // namespace Priston::Render
