#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "render/backends/vulkan/VulkanCore.h"

namespace Priston::Render
{
// The frame's shadow casters as one bottom-level acceleration structure (one
// geometry per caster range) under a single top-level instance, for ray
// queries in the stage programs. Caster draws replayed in capture mode write
// their displaced vertices, relative to the scene origin, into the pose
// buffer (ray_pose.glsl); Build copies their index ranges, builds both
// structures and fills the cutout texture array. Each frame uses a slot no
// submission still reads; a pose buffer too small for the frame's casters
// skips that frame (raster cascades remain) and grows for the next one.
class VulkanRayScene
{
  public:
    VulkanRayScene() = default;
    VulkanRayScene(const VulkanRayScene &) = delete;
    VulkanRayScene &operator=(const VulkanRayScene &) = delete;
    ~VulkanRayScene();

    // False when the device has no ray queries.
    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    bool Ready() const { return device_ != nullptr; }

    // Starts the frame's capture around origin (world units); false when no
    // slot is free.
    bool BeginCapture(const float origin[3]);
    bool Capturing() const { return capturing_; }
    const float *Origin() const { return origin_; }
    // The target bound while capture draws run (they rasterize nothing).
    Vulkan::Image *CaptureTarget() { return target_.get(); }
    VkBuffer PoseBuffer() const;
    // The first pose vertex of a draw that references vertexCount vertices;
    // ~0u when the pose buffer is full.
    std::uint32_t ReserveVertices(std::uint32_t vertexCount);
    // One caster range drawn from indexBuffer (32-bit indices) into the
    // vertices reserved at vertexBase. A cutout (alphaRef above zero) tests
    // alpha the way shadow.frag does; one without a texture casts nothing.
    // color (may be null), baseColor (linear RGB) and unlit (a native material
    // that takes no light) shade reflection hits.
    void AddGeometry(std::uint32_t vertexBase, std::uint32_t vertexCount, VkBuffer indexBuffer,
        std::uint32_t firstIndex, std::uint32_t indexCount, Vulkan::Image *alpha, VkSampler sampler, float alphaRef,
        bool nativeMaterial, bool nativeTexture, float baseAlpha, Vulkan::Image *color, const float baseColor[3],
        bool unlit);
    // Ends the capture and records the copies and builds; false leaves the
    // frame without a scene.
    bool Build(Vulkan::Context &context);
    // A scene was built this frame.
    bool Built() const { return built_; }
    // Binds the scene to a ray-query program (bindings 4-7 and set 1).
    void Bind(Vulkan::Context &context);
    void EndFrame() { built_ = capturing_ = false; }

  private:
    struct Geometry
    {
        std::uint32_t vertexBase, vertexCount;
        VkBuffer indexBuffer;
        std::uint32_t sourceFirst, indexCount, sceneFirst;
        std::uint32_t texture;
        std::uint32_t flags;
        float alphaRef, baseAlpha;
        std::uint32_t colorTexture, baseColor;
    };
    // Index of the image in the scene texture array. An optional (color) image
    // past three quarters of the array's capacity is left out (kNoTexture),
    // keeping room for the cutouts that shadows need.
    std::uint32_t TextureIndex(Vulkan::Image *image, VkSampler sampler, bool optional);
    struct Slot
    {
        Vulkan::Buffer pose, indices, records, instances, scratch;
        Vulkan::AccelerationStructure bottom, top;
        std::uint32_t poseCapacity = 0, indexCapacity = 0, recordCapacity = 0;
        VkDescriptorPool pool = VK_NULL_HANDLE;
        VkDescriptorSet textures = VK_NULL_HANDLE;
        std::uint32_t textureCapacity = 0;
        std::uint64_t retireSerial = 0;
    };

    void Release(Slot &slot);
    bool EnsureBuffer(Vulkan::Buffer &buffer, VkDeviceSize bytes, VkBufferUsageFlags usage, bool hostVisible,
        const char *name);
    bool EnsureStructure(Vulkan::AccelerationStructure &structure, VkAccelerationStructureTypeKHR type,
        VkDeviceSize bytes, const char *name);
    bool EnsureTextures(Slot &slot, std::uint32_t count);

    Vulkan::Device *device_ = nullptr;
    std::unique_ptr<Vulkan::Image> target_;
    std::vector<std::unique_ptr<Slot>> slots_;
    Slot *current_ = nullptr;
    std::vector<Geometry> geometries_;
    std::vector<std::pair<Vulkan::Image *, VkSampler>> textures_;
    float origin_[3] = {};
    std::uint32_t poseUsed_ = 0, poseDemand_ = 0;
    std::uint32_t poseTarget_ = 1u << 16;
    bool capturing_ = false, built_ = false;
};
} // namespace Priston::Render
