#pragma once

#include <d3d11.h>

namespace Priston::Render
{
// Immutable GPU generation. Frame leases are released before device teardown.
struct D3D11SkinnedGeometry
{
    D3D11SkinnedGeometry(ID3D11Buffer* vertexBufferValue, ID3D11Buffer* indexBufferValue) : vertexBuffer(vertexBufferValue), indexBuffer(indexBufferValue) {}
    D3D11SkinnedGeometry(const D3D11SkinnedGeometry&) = delete;
    D3D11SkinnedGeometry& operator=(const D3D11SkinnedGeometry&) = delete;
    ~D3D11SkinnedGeometry()
    {
        if(vertexBuffer) vertexBuffer->Release();
        if(indexBuffer) indexBuffer->Release();
    }
    ID3D11Buffer* vertexBuffer;
    ID3D11Buffer* indexBuffer;
};
}
