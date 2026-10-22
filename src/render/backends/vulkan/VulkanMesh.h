#pragma once

#include <memory>
#include <vector>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/shared/MeshMetadata.h"

namespace Priston::Render
{
// A buffer released through its device once no submission uses it.
struct VulkanBufferOwner
{
    VulkanBufferOwner(Vulkan::Device &deviceValue) : device(&deviceValue) {}
    VulkanBufferOwner(const VulkanBufferOwner &) = delete;
    VulkanBufferOwner &operator=(const VulkanBufferOwner &) = delete;
    ~VulkanBufferOwner() { device->DestroyBuffer(buffer); }
    Vulkan::Device *device;
    Vulkan::Buffer buffer;
};

// Static meshes live in device-local buffers. Dynamic meshes write each update
// into a host-visible generation no submission still reads.
class VulkanMesh : public MeshMetadata
{
  public:
    VulkanMesh() = default;
    VulkanMesh(const VulkanMesh &) = delete;
    VulkanMesh &operator=(const VulkanMesh &) = delete;
    ~VulkanMesh();

    bool Upload(Vulkan::Device *device, const StageMesh &mesh);
    // New generation sharing the vertex buffer; captured snapshots keep theirs.
    bool ReplaceIndices(Vulkan::Device *device, const StageMesh &mesh);
    bool UpdateDynamic(Vulkan::Device *device, Vulkan::Context *context, const ActorFrameMesh &mesh);
    bool UpdateDeformed(Vulkan::Device *device, Vulkan::Context *context, const ActorFrameMesh &mesh);
    void Shutdown();
    // The returned mesh owns a point-in-time view of the GPU generation and
    // draw metadata.  It is safe to keep while the live mesh is updated.
    std::shared_ptr<const VulkanMesh> CaptureSnapshot() const;
    void CaptureSnapshotInto(VulkanMesh &destination) const;

    bool Empty() const
    {
        return !HasGpuBuffers() || indexCount_ == 0;
    }
    VkBuffer VertexBuffer() const;
    VkBuffer IndexBuffer() const;
    // Static meshes: per vertex, its small piece's sphere (LampFixtureSpheres).
    VkBuffer FixtureBuffer() const;
    unsigned int VertexStride() const
    {
        return sizeof(WorldVertex);
    }

  private:
    struct GpuBuffers
    {
        std::shared_ptr<VulkanBufferOwner> vertex, index, fixture;
        unsigned int vertexCapacity = 0, indexCapacity = 0;
        // The index generation the buffer holds and the submission after which
        // it may be written again.
        std::uint64_t indexGeneration = 0;
        std::uint64_t retireSerial = 0;
    };

    static std::shared_ptr<VulkanBufferOwner> CreateStatic(Vulkan::Device &device, const void *data, std::size_t bytes,
        VkBufferUsageFlags usage, const char *name);
    std::shared_ptr<GpuBuffers> AcquireDynamic(Vulkan::Device &device, unsigned int vertexCapacity,
        unsigned int indexCapacity);
    void RetireCurrent(Vulkan::Device &device);
    static void Write(Vulkan::Device &device, VulkanBufferOwner &owner, const void *data, std::size_t bytes);
    bool HasGpuBuffers() const;

    std::shared_ptr<GpuBuffers> gpuBuffers_;
    std::vector<std::shared_ptr<GpuBuffers>> spare_;
    std::uint64_t indexGeneration_ = 0;
    bool dynamic_ = false;
};
} // namespace Priston::Render
