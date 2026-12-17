#pragma once

#include "render/scene/RenderMesh.h"

#include <memory>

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
        return shared_ ? *shared_ : batches_;
    }

  protected:
    void ResetMetadata()
    {
        vertexCount_ = indexCount_ = vertexCapacity_ = indexCapacity_ = 0;
        batches_.clear();
        shared_.reset();
        InvalidateReplayBatches();
    }
    // A snapshot shares one replay copy of the batches per generation instead of copying them: the copy is made at the
    // first capture after the batches change, and every capture until the next change shares it.
    void CaptureMetadataInto(MeshMetadata &destination) const
    {
        destination.vertexCount_ = vertexCount_;
        destination.indexCount_ = indexCount_;
        destination.vertexCapacity_ = vertexCapacity_;
        destination.indexCapacity_ = indexCapacity_;
        if (shared_)
            replay_ = shared_;
        if (!replay_)
        {
            auto copy = std::make_shared<std::vector<MeshBatch>>(Batches());
            // Replay owns material state separately from mutable legacy materials.
            for (auto &batch : *copy)
                batch.legacyMaterial = nullptr;
            replay_ = std::move(copy);
        }
        destination.batches_.clear();
        destination.shared_ = replay_;
    }
    // The batches changed (metadata, bounds): the next capture makes a new replay copy.
    void InvalidateReplayBatches()
    {
        replay_.reset();
    }
    void SetMetadata(const std::vector<WorldVertex> &vertices, const std::vector<unsigned int> &indices,
                     const std::vector<MeshBatch> &batches, unsigned int vertexCapacity, unsigned int indexCapacity)
    {
        vertexCount_ = static_cast<unsigned int>(vertices.size());
        indexCount_ = static_cast<unsigned int>(indices.size());
        vertexCapacity_ = vertexCapacity;
        indexCapacity_ = indexCapacity;
        batches_ = batches;
        shared_.reset();
        UpdateBatchBounds(batches_, vertices, indices);
        InvalidateReplayBatches();
    }
    unsigned int vertexCount_ = 0;
    unsigned int indexCount_ = 0;
    unsigned int vertexCapacity_ = 0;
    unsigned int indexCapacity_ = 0;
    std::vector<MeshBatch> batches_;
    // A snapshot's batches: its source's replay copy.
    std::shared_ptr<const std::vector<MeshBatch>> shared_;
    // A source's replay copy for its snapshots, until its batches change.
    mutable std::shared_ptr<const std::vector<MeshBatch>> replay_;
};
} // namespace Priston::Render
