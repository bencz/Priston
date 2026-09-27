#pragma once

#include <d3d11.h>
#include <memory>
#include <vector>

#include "render/shared/MeshMetadata.h"

namespace Priston
{
namespace Render
{
class D3D11Mesh : public MeshMetadata
{
  public:
    D3D11Mesh();

    D3D11Mesh(const D3D11Mesh &) = delete;
    D3D11Mesh &operator=(const D3D11Mesh &) = delete;
    ~D3D11Mesh();

    bool Upload(ID3D11Device *device, const StageMesh &mesh);
    // New generation sharing the vertex buffer; captured snapshots keep theirs.
    bool ReplaceIndices(ID3D11Device *device, const StageMesh &mesh);
    bool UpdateDynamic(ID3D11Device *device, ID3D11DeviceContext *context, const ActorFrameMesh &mesh);
    bool UpdateDeformed(ID3D11Device *device, ID3D11DeviceContext *context, const ActorFrameMesh &mesh);
    void Shutdown();
    // The returned mesh owns a point-in-time view of the GPU generation and
    // draw metadata.  It is safe to keep while the live mesh is updated.
    std::shared_ptr<const D3D11Mesh> CaptureSnapshot() const;
    void CaptureSnapshotInto(D3D11Mesh &destination) const;

    bool Empty() const
    {
        return !HasGpuBuffers() || indexCount_ == 0;
    }
    ID3D11Buffer *VertexBuffer() const;
    ID3D11Buffer *IndexBuffer() const;
    unsigned int VertexStride() const
    {
        return sizeof(WorldVertex);
    }

  private:
    struct GpuBuffers
    {
        GpuBuffers();
        ~GpuBuffers();

        ID3D11Buffer *vertexBuffer;
        ID3D11Buffer *indexBuffer;
    };

    static std::shared_ptr<GpuBuffers> CreateDynamicBuffers(ID3D11Device *device, unsigned int vertexCapacity,
                                                            unsigned int indexCapacity);
    bool HasGpuBuffers() const;

    std::shared_ptr<GpuBuffers> gpuBuffers_;
    bool dynamic_;
};
}
}
