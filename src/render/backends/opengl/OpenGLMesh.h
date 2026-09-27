#pragma once

#include <memory>
#include <vector>

#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/shared/MeshMetadata.h"

namespace Priston
{
namespace Render
{
class OpenGLMesh : public MeshMetadata
{
  public:
    OpenGLMesh();

    OpenGLMesh(const OpenGLMesh &) = delete;
    OpenGLMesh &operator=(const OpenGLMesh &) = delete;
    ~OpenGLMesh();

    void Shutdown();
    bool Upload(OpenGLRenderBackend *device, const StageMesh &mesh);
    // New generation sharing the vertex buffer; captured snapshots keep theirs.
    bool ReplaceIndices(OpenGLRenderBackend *device, const StageMesh &mesh);
    bool UpdateDynamic(OpenGLRenderBackend *device, OpenGLRenderBackend *context, const ActorFrameMesh &mesh);
    bool UpdateDeformed(OpenGLRenderBackend *device, OpenGLRenderBackend *context, const ActorFrameMesh &mesh);
    // The returned mesh owns a point-in-time view of the GPU generation and
    // draw metadata.  It is safe to keep while the live mesh is updated.
    std::shared_ptr<const OpenGLMesh> CaptureSnapshot() const;
    void CaptureSnapshotInto(OpenGLMesh &destination) const;

    bool Empty() const
    {
        return !HasGpuBuffers() || indexCount_ == 0;
    }

    GLuint VertexBuffer() const;
    GLuint IndexBuffer() const;
    GLuint VertexArray() const;
    bool HasGpuBuffers() const;

  private:
    struct SharedBuffer
    {
        GLuint name = 0;
        ~SharedBuffer();
    };
    struct GpuBuffers
    {
        GpuBuffers();
        ~GpuBuffers();

        GLuint vertexArray;
        GLuint vertexBuffer;
        GLuint indexBuffer;
        // Owns vertexBuffer, which index generations of one mesh may share.
        std::shared_ptr<SharedBuffer> vertexStorage;
    };

    static std::shared_ptr<GpuBuffers> CreateGpuBuffers();
    bool UploadDynamicBuffers(const std::shared_ptr<GpuBuffers> &buffers, unsigned int vertexCapacity,
                              unsigned int indexCapacity, const std::vector<WorldVertex> &vertices,
                              const std::vector<unsigned int> &indices, bool reallocate);

    std::shared_ptr<GpuBuffers> gpuBuffers_;
};
}
}
