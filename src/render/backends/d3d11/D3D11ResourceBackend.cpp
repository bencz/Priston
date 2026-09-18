#include "render/backends/d3d11/D3D11ResourceBackend.h"
#include "core/diagnostics/Log.h"
#include "render/resources/BufferBounds.h"

namespace Priston::Render
{
std::shared_ptr<D3D11SkinnedGeometry> D3D11ResourceBackend::UploadSkinned(Device *device,
                                                                          const std::vector<SkinnedVertex> &vertices,
                                                                          const std::vector<unsigned int> &indices)
{
    auto geometry = std::make_shared<D3D11SkinnedGeometry>(nullptr, nullptr);
    std::uint32_t vertexByteWidth = 0;
    std::uint32_t indexByteWidth = 0;
    if (!TryD3D11ByteWidth(vertices.size(), sizeof(SkinnedVertex), &vertexByteWidth) ||
        !TryD3D11ByteWidth(indices.size(), sizeof(unsigned int), &indexByteWidth))
    {
        Log::getInstance()->output(LOG_ERROR, "D3D11 skinned mesh upload skipped: buffer is too large");
        return {};
    }

    D3D11_BUFFER_DESC vertexDesc = {};
    vertexDesc.Usage = D3D11_USAGE_IMMUTABLE;
    vertexDesc.ByteWidth = vertexByteWidth;
    vertexDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA vertexData = {};
    vertexData.pSysMem = vertices.data();
    if (FAILED(device->CreateBuffer(&vertexDesc, &vertexData, &geometry->vertexBuffer)))
        return {};

    D3D11_BUFFER_DESC indexDesc = {};
    indexDesc.Usage = D3D11_USAGE_IMMUTABLE;
    indexDesc.ByteWidth = indexByteWidth;
    indexDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
    D3D11_SUBRESOURCE_DATA indexData = {};
    indexData.pSysMem = indices.data();
    if (FAILED(device->CreateBuffer(&indexDesc, &indexData, &geometry->indexBuffer)))
    {

        return {};
    }

    return geometry;
}
} // namespace Priston::Render
