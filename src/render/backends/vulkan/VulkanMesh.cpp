#include "render/backends/vulkan/VulkanMesh.h"

#include <cassert>
#include <cstring>

#include "core/diagnostics/Log.h"
#include "render/shared/LampFixtures.h"

namespace Priston::Render
{
namespace
{
// Renamed generations kept per mesh; a mesh updated every frame cycles through
// one per frame in flight plus the one being written.
constexpr std::size_t kMaxSpareGenerations = Vulkan::kFramesInFlight + 2;
constexpr VkDeviceSize kMaxBufferBytes = 1ull << 31;

bool Fits(std::size_t count, std::size_t stride)
{
    return count > 0 && count <= kMaxBufferBytes / stride;
}
} // namespace

VulkanMesh::~VulkanMesh()
{
    Shutdown();
}

VkBuffer VulkanMesh::VertexBuffer() const
{
    return gpuBuffers_ && gpuBuffers_->vertex ? gpuBuffers_->vertex->buffer.buffer : VK_NULL_HANDLE;
}

VkBuffer VulkanMesh::IndexBuffer() const
{
    return gpuBuffers_ && gpuBuffers_->index ? gpuBuffers_->index->buffer.buffer : VK_NULL_HANDLE;
}

VkBuffer VulkanMesh::FixtureBuffer() const
{
    return gpuBuffers_ && gpuBuffers_->fixture ? gpuBuffers_->fixture->buffer.buffer : VK_NULL_HANDLE;
}

bool VulkanMesh::HasGpuBuffers() const
{
    return VertexBuffer() && IndexBuffer();
}

std::shared_ptr<const VulkanMesh> VulkanMesh::CaptureSnapshot() const
{
    auto snapshot = std::make_shared<VulkanMesh>();
    CaptureSnapshotInto(*snapshot);
    return snapshot;
}

void VulkanMesh::CaptureSnapshotInto(VulkanMesh &destination) const
{
    assert(this != &destination);
    if(this == &destination)
        return;
    destination.gpuBuffers_ = gpuBuffers_;
    destination.dynamic_ = dynamic_;
    CaptureMetadataInto(destination);
}

void VulkanMesh::Shutdown()
{
    gpuBuffers_.reset();
    spare_.clear();
    dynamic_ = false;
    ResetMetadata();
}

std::shared_ptr<VulkanBufferOwner> VulkanMesh::CreateStatic(Vulkan::Device &device, const void *data,
    std::size_t bytes, VkBufferUsageFlags usage, const char *name)
{
    auto owner = std::make_shared<VulkanBufferOwner>(device);
    if(!device.CreateBuffer(owner->buffer, bytes, usage, false, name))
        return {};
    device.Immediate().UploadBuffer(owner->buffer.buffer, 0, data, bytes);
    return owner;
}

void VulkanMesh::Write(Vulkan::Device &device, VulkanBufferOwner &owner, const void *data, std::size_t bytes)
{
    std::memcpy(owner.buffer.mapped, data, bytes);
    vmaFlushAllocation(device.Allocator(), owner.buffer.allocation, 0, bytes);
}

std::shared_ptr<VulkanMesh::GpuBuffers> VulkanMesh::AcquireDynamic(Vulkan::Device &device,
    unsigned int vertexCapacity, unsigned int indexCapacity)
{
    const std::uint64_t completed = device.CompletedSerial();
    for(auto spare = spare_.begin(); spare != spare_.end();)
    {
        if((*spare)->retireSerial > completed)
        {
            ++spare;
            continue;
        }
        if((*spare)->vertexCapacity >= vertexCapacity && (*spare)->indexCapacity >= indexCapacity)
        {
            auto found = std::move(*spare);
            spare_.erase(spare);
            return found;
        }
        spare = spare_.erase(spare);
    }
    auto buffers = std::make_shared<GpuBuffers>();
    buffers->vertex = std::make_shared<VulkanBufferOwner>(device);
    buffers->index = std::make_shared<VulkanBufferOwner>(device);
    if(!device.CreateBuffer(buffers->vertex->buffer, static_cast<VkDeviceSize>(vertexCapacity) * sizeof(WorldVertex),
           VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, true, "dynamic mesh vertices") ||
        !device.CreateBuffer(buffers->index->buffer, static_cast<VkDeviceSize>(indexCapacity) * sizeof(unsigned int),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, "dynamic mesh indices"))
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan dynamic mesh buffers (%u vertices, %u indices) failed",
            vertexCapacity, indexCapacity);
        return {};
    }
    buffers->vertexCapacity = vertexCapacity;
    buffers->indexCapacity = indexCapacity;
    return buffers;
}

// A generation snapshots still hold goes with its last snapshot.
void VulkanMesh::RetireCurrent(Vulkan::Device &device)
{
    if(!gpuBuffers_ || gpuBuffers_.use_count() != 1)
        return;
    gpuBuffers_->retireSerial = device.RecordingSerial();
    spare_.push_back(std::move(gpuBuffers_));
    if(spare_.size() > kMaxSpareGenerations)
        spare_.erase(spare_.begin());
}

bool VulkanMesh::Upload(Vulkan::Device *device, const StageMesh &mesh)
{
    if(!device || mesh.Empty())
        return false;
    const std::vector<WorldVertex> &vertices = mesh.Vertices();
    const std::vector<unsigned int> &indices = mesh.Indices();
    if(!Fits(vertices.size(), sizeof(WorldVertex)) || !Fits(indices.size(), sizeof(unsigned int)))
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan mesh upload skipped: buffer is too large");
        return false;
    }
    auto buffers = std::make_shared<GpuBuffers>();
    buffers->vertex = CreateStatic(*device, vertices.data(), vertices.size() * sizeof(WorldVertex),
        VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, "mesh vertices");
    buffers->index = buffers->vertex ? CreateStatic(*device, indices.data(), indices.size() * sizeof(unsigned int),
        VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, "mesh indices") : nullptr;
    if(!buffers->index)
        return false;
    const auto fixtures = LampFixtureSpheres(vertices, indices);
    buffers->fixture = CreateStatic(*device, fixtures.data(), fixtures.size() * sizeof(fixtures[0]),
        VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, "mesh lamp fixtures");
    if(!buffers->fixture)
        return false;
    gpuBuffers_ = buffers;
    spare_.clear();
    dynamic_ = false;
    SetMetadata(vertices, indices, mesh.Batches(), static_cast<unsigned int>(vertices.size()),
        static_cast<unsigned int>(indices.size()));
    return true;
}

bool VulkanMesh::ReplaceIndices(Vulkan::Device *device, const StageMesh &mesh)
{
    const std::vector<unsigned int> &indices = mesh.Indices();
    if(!device || dynamic_ || !HasGpuBuffers() || mesh.Vertices().size() != vertexCount_ ||
        indices.size() < indexCount_ || mesh.Batches().size() != batches_.size() ||
        !Fits(indices.size(), sizeof(unsigned int)))
        return false;
    auto buffers = std::make_shared<GpuBuffers>();
    buffers->vertex = gpuBuffers_->vertex;
    buffers->fixture = gpuBuffers_->fixture;
    buffers->index = CreateStatic(*device, indices.data(), indices.size() * sizeof(unsigned int),
        VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, "mesh LOD indices");
    if(!buffers->index)
        return false;
    gpuBuffers_ = buffers;
    SetMetadata(mesh.Vertices(), indices, mesh.Batches(), vertexCount_, static_cast<unsigned int>(indices.size()));
    return true;
}

bool VulkanMesh::UpdateDeformed(Vulkan::Device *device, Vulkan::Context *context, const ActorFrameMesh &mesh)
{
    if(Empty())
        return UpdateDynamic(device, context, mesh);
    if(!device || !context || !dynamic_ || mesh.Vertices().size() != vertexCount_ ||
        mesh.Indices().size() != indexCount_)
        return false;
    auto target = AcquireDynamic(*device, vertexCapacity_, indexCapacity_);
    if(!target)
        return false;
    Write(*device, *target->vertex, mesh.Vertices().data(), mesh.Vertices().size() * sizeof(WorldVertex));
    if(target->indexGeneration != indexGeneration_)
    {
        Write(*device, *target->index, mesh.Indices().data(), mesh.Indices().size() * sizeof(unsigned int));
        target->indexGeneration = indexGeneration_;
    }
    RetireCurrent(*device);
    gpuBuffers_ = target;
    UpdateBatchBounds(batches_, mesh.Vertices(), mesh.Indices());
    return true;
}

bool VulkanMesh::UpdateDynamic(Vulkan::Device *device, Vulkan::Context *context, const ActorFrameMesh &mesh)
{
    if(!device || !context || mesh.Empty())
        return false;
    const std::vector<WorldVertex> &vertices = mesh.Vertices();
    const std::vector<unsigned int> &indices = mesh.Indices();
    if(!Fits(vertices.size(), sizeof(WorldVertex)) || !Fits(indices.size(), sizeof(unsigned int)))
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan dynamic mesh update skipped: buffer is too large");
        return false;
    }
    const unsigned int requiredVertices = static_cast<unsigned int>(vertices.size());
    const unsigned int requiredIndices = static_cast<unsigned int>(indices.size());
    unsigned int vertexCapacity = vertexCapacity_;
    unsigned int indexCapacity = indexCapacity_;
    if(!dynamic_ || !HasGpuBuffers() || vertexCapacity < requiredVertices || indexCapacity < requiredIndices)
    {
        vertexCapacity = requiredVertices + requiredVertices / 2;
        indexCapacity = requiredIndices + requiredIndices / 2;
        if(!Fits(vertexCapacity, sizeof(WorldVertex)))
            vertexCapacity = requiredVertices;
        if(!Fits(indexCapacity, sizeof(unsigned int)))
            indexCapacity = requiredIndices;
    }
    auto target = AcquireDynamic(*device, vertexCapacity, indexCapacity);
    if(!target)
        return false;
    Write(*device, *target->vertex, vertices.data(), vertices.size() * sizeof(WorldVertex));
    Write(*device, *target->index, indices.data(), indices.size() * sizeof(unsigned int));
    target->indexGeneration = ++indexGeneration_;
    if(dynamic_)
        RetireCurrent(*device);
    gpuBuffers_ = target;
    dynamic_ = true;
    SetMetadata(vertices, indices, mesh.Batches(), target->vertexCapacity, target->indexCapacity);
    return true;
}
} // namespace Priston::Render
