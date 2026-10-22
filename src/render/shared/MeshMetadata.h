#pragma once

#include "render/scene/RenderMesh.h"

namespace Priston::Render
{
// CPU draw metadata follows each immutable GPU generation captured for replay.
class MeshMetadata
{
  public:
    unsigned int IndexCount() const
    {
        return indexCount_;
    }
    unsigned int VertexCount() const
    {
        return vertexCount_;
    }
    const std::vector<MeshBatch> &Batches() const
    {
        return batches_;
    }

  protected:
    void ResetMetadata()
    {
        vertexCount_ = indexCount_ = vertexCapacity_ = indexCapacity_ = 0;
        batches_.clear();
    }
    void CaptureMetadataInto(MeshMetadata &destination) const
    {
        destination.vertexCount_ = vertexCount_;
        destination.indexCount_ = indexCount_;
        destination.vertexCapacity_ = vertexCapacity_;
        destination.indexCapacity_ = indexCapacity_;
        destination.batches_ = batches_;
        // Replay owns material state separately from mutable legacy materials.
        for (auto &batch : destination.batches_)
            batch.legacyMaterial = nullptr;
    }
    void SetMetadata(const std::vector<WorldVertex> &vertices, const std::vector<unsigned int> &indices,
                     const std::vector<MeshBatch> &batches, unsigned int vertexCapacity, unsigned int indexCapacity)
    {
        vertexCount_ = static_cast<unsigned int>(vertices.size());
        indexCount_ = static_cast<unsigned int>(indices.size());
        vertexCapacity_ = vertexCapacity;
        indexCapacity_ = indexCapacity;
        batches_ = batches;
        UpdateBatchBounds(batches_, vertices, indices);
    }
    unsigned int vertexCount_ = 0;
    unsigned int indexCount_ = 0;
    unsigned int vertexCapacity_ = 0;
    unsigned int indexCapacity_ = 0;
    std::vector<MeshBatch> batches_;
};
} // namespace Priston::Render
