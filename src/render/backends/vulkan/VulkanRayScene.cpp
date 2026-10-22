#include "render/backends/vulkan/VulkanRayScene.h"

#include <algorithm>
#include <cstring>

#include "core/diagnostics/Log.h"

namespace Priston::Render
{
namespace
{
// Two vectors per posed vertex (ray_pose.glsl).
constexpr VkDeviceSize kPoseVertexBytes = 32;
// The geometry record of ray_scene.glsl.
struct GeometryRecord
{
    std::uint32_t vertexBase, firstIndex, texture, flags;
    float alphaRef, baseAlpha;
    std::uint32_t colorTexture, baseColor;
};
static_assert(sizeof(GeometryRecord) == 32, "ray_scene.glsl RayGeometry layout");
constexpr std::uint32_t kNativeMaterial = 1, kNativeTexture = 2, kUnlitMaterial = 4;
// A geometry without a color image (ray_scene.glsl kRayNoTexture).
constexpr std::uint32_t kNoTexture = ~0u;

std::uint32_t PackColor(const float rgb[3])
{
    std::uint32_t packed = 0xFF000000u;
    for(unsigned int channel = 0; channel < 3; ++channel)
        packed |= static_cast<std::uint32_t>(std::clamp(rgb[channel], 0.0f, 1.0f) * 255.0f + 0.5f) << (8 * channel);
    return packed;
}

VkDeviceSize AlignUp(VkDeviceSize value, VkDeviceSize alignment)
{
    return (value + alignment - 1) / alignment * alignment;
}
} // namespace

VulkanRayScene::~VulkanRayScene()
{
    Shutdown();
}

bool VulkanRayScene::Initialize(Vulkan::Device *device)
{
    Shutdown();
    if(!device || !device->Ready() || !device->Info().rayQuery)
        return false;
    Vulkan::ImageDesc desc;
    desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    target_ = device->CreateImage(desc, "ray scene capture target");
    if(!target_)
        return false;
    device_ = device;
    return true;
}

void VulkanRayScene::Release(Slot &slot)
{
    for(Vulkan::Buffer *buffer : {&slot.pose, &slot.indices, &slot.records, &slot.instances, &slot.scratch})
        device_->DestroyBuffer(*buffer);
    device_->DestroyAccelerationStructure(slot.bottom);
    device_->DestroyAccelerationStructure(slot.top);
    if(slot.pool)
    {
        VkDevice handle = device_->Handle();
        const VkDescriptorPool pool = slot.pool;
        device_->DestroyLater([handle, pool] { vkDestroyDescriptorPool(handle, pool, nullptr); });
    }
    slot = Slot{};
}

void VulkanRayScene::Shutdown()
{
    if(device_)
        for(auto &slot : slots_)
            Release(*slot);
    slots_.clear();
    current_ = nullptr;
    geometries_.clear();
    textures_.clear();
    target_.reset();
    capturing_ = built_ = false;
    device_ = nullptr;
}

bool VulkanRayScene::EnsureBuffer(Vulkan::Buffer &buffer, VkDeviceSize bytes, VkBufferUsageFlags usage,
    bool hostVisible, const char *name)
{
    if(buffer.buffer && buffer.size >= bytes)
        return true;
    device_->DestroyBuffer(buffer);
    return device_->CreateBuffer(buffer, bytes, usage, hostVisible, name);
}

bool VulkanRayScene::EnsureStructure(Vulkan::AccelerationStructure &structure, VkAccelerationStructureTypeKHR type,
    VkDeviceSize bytes, const char *name)
{
    if(structure.handle && structure.storage.size >= bytes)
        return true;
    device_->DestroyAccelerationStructure(structure);
    // Headroom keeps a scene that grows a little from rebuilding storage.
    return device_->CreateAccelerationStructure(structure, type, AlignUp(bytes + bytes / 4, 256), name);
}

bool VulkanRayScene::BeginCapture(const float origin[3])
{
    built_ = capturing_ = false;
    current_ = nullptr;
    if(!device_)
        return false;
    const std::uint64_t completed = device_->CompletedSerial();
    for(auto &slot : slots_)
        if(slot->retireSerial <= completed)
        {
            current_ = slot.get();
            break;
        }
    if(!current_ && slots_.size() <= Vulkan::kFramesInFlight)
    {
        slots_.push_back(std::make_unique<Slot>());
        current_ = slots_.back().get();
    }
    if(!current_)
        return false;
    if(current_->poseCapacity < poseTarget_)
    {
        if(!EnsureBuffer(current_->pose, poseTarget_ * kPoseVertexBytes,
               VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
                   VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR,
               false, "ray scene poses"))
        {
            current_->poseCapacity = 0;
            current_ = nullptr;
            return false;
        }
        current_->poseCapacity = poseTarget_;
    }
    current_->retireSerial = device_->RecordingSerial();
    std::copy_n(origin, 3, origin_);
    geometries_.clear();
    textures_.clear();
    poseUsed_ = poseDemand_ = 0;
    capturing_ = true;
    return true;
}

VkBuffer VulkanRayScene::PoseBuffer() const
{
    return current_ ? current_->pose.buffer : VK_NULL_HANDLE;
}

std::uint32_t VulkanRayScene::ReserveVertices(std::uint32_t vertexCount)
{
    if(!capturing_ || !vertexCount)
        return ~0u;
    poseDemand_ += vertexCount;
    if(vertexCount > current_->poseCapacity - poseUsed_)
        return ~0u;
    const std::uint32_t base = poseUsed_;
    poseUsed_ += vertexCount;
    return base;
}

std::uint32_t VulkanRayScene::TextureIndex(Vulkan::Image *image, VkSampler sampler, bool optional)
{
    const auto key = std::make_pair(image, sampler);
    const auto found = std::find(textures_.begin(), textures_.end(), key);
    if(found != textures_.end())
        return static_cast<std::uint32_t>(found - textures_.begin());
    if(optional && textures_.size() + 1 > device_->Info().sceneTextureCapacity / 4 * 3)
        return kNoTexture;
    textures_.push_back(key);
    return static_cast<std::uint32_t>(textures_.size() - 1);
}

void VulkanRayScene::AddGeometry(std::uint32_t vertexBase, std::uint32_t vertexCount, VkBuffer indexBuffer,
    std::uint32_t firstIndex, std::uint32_t indexCount, Vulkan::Image *alpha, VkSampler sampler, float alphaRef,
    bool nativeMaterial, bool nativeTexture, float baseAlpha, Vulkan::Image *color, const float baseColor[3],
    bool unlit)
{
    indexCount -= indexCount % 3;
    if(!capturing_ || vertexBase == ~0u || !vertexCount || !indexBuffer || !indexCount)
        return;
    // shadow.frag samples an empty slot as zero alpha: such a cutout never casts.
    const bool cutout = alphaRef > 0.0f;
    const bool sampled = cutout && (!nativeMaterial || nativeTexture);
    if(sampled && !alpha)
        return;
    const std::uint32_t texture = sampled ? TextureIndex(alpha, sampler, false) : 0;
    Geometry geometry{};
    geometry.vertexBase = vertexBase;
    geometry.vertexCount = vertexCount;
    geometry.indexBuffer = indexBuffer;
    geometry.sourceFirst = firstIndex;
    geometry.indexCount = indexCount;
    geometry.texture = texture;
    geometry.flags = (nativeMaterial ? kNativeMaterial : 0) | (nativeTexture ? kNativeTexture : 0) |
        (unlit ? kUnlitMaterial : 0);
    geometry.alphaRef = cutout ? alphaRef : 0.0f;
    geometry.baseAlpha = baseAlpha;
    geometry.colorTexture = color ? TextureIndex(color, sampler, true) : kNoTexture;
    geometry.baseColor = PackColor(baseColor);
    geometries_.push_back(geometry);
}

bool VulkanRayScene::EnsureTextures(Slot &slot, std::uint32_t count)
{
    count = std::max(count, 1u);
    if(slot.textures && slot.textureCapacity >= count)
        return true;
    const std::uint32_t limit = device_->Info().sceneTextureCapacity;
    if(count > limit)
        return false;
    if(slot.pool)
    {
        VkDevice handle = device_->Handle();
        const VkDescriptorPool pool = slot.pool;
        device_->DestroyLater([handle, pool] { vkDestroyDescriptorPool(handle, pool, nullptr); });
        slot.pool = VK_NULL_HANDLE;
        slot.textures = VK_NULL_HANDLE;
    }
    const std::uint32_t capacity = std::min(limit, std::max(64u, count + count / 2));
    const VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, capacity};
    VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    poolInfo.maxSets = 1;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &size;
    if(vkCreateDescriptorPool(device_->Handle(), &poolInfo, nullptr, &slot.pool) != VK_SUCCESS)
        return false;
    VkDescriptorSetVariableDescriptorCountAllocateInfo variable{
        VK_STRUCTURE_TYPE_DESCRIPTOR_SET_VARIABLE_DESCRIPTOR_COUNT_ALLOCATE_INFO};
    variable.descriptorSetCount = 1;
    variable.pDescriptorCounts = &capacity;
    const VkDescriptorSetLayout layout = device_->SceneTextureLayout();
    VkDescriptorSetAllocateInfo allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    allocate.pNext = &variable;
    allocate.descriptorPool = slot.pool;
    allocate.descriptorSetCount = 1;
    allocate.pSetLayouts = &layout;
    if(vkAllocateDescriptorSets(device_->Handle(), &allocate, &slot.textures) != VK_SUCCESS)
    {
        slot.textures = VK_NULL_HANDLE;
        return false;
    }
    slot.textureCapacity = capacity;
    return true;
}

bool VulkanRayScene::Build(Vulkan::Context &context)
{
    capturing_ = false;
    built_ = false;
    if(!current_)
        return false;
    Slot &slot = *current_;
    if(poseDemand_ > slot.poseCapacity)
    {
        poseTarget_ = std::max(poseTarget_, poseDemand_ + poseDemand_ / 4);
        return false;
    }
    if(geometries_.empty() || !context.CommandBuffer())
        return false;

    std::uint32_t indexTotal = 0;
    for(Geometry &geometry : geometries_)
    {
        geometry.sceneFirst = indexTotal;
        indexTotal += geometry.indexCount;
    }
    const auto recordCount = static_cast<std::uint32_t>(geometries_.size());
    if(!EnsureBuffer(slot.indices, static_cast<VkDeviceSize>(indexTotal) * sizeof(std::uint32_t),
           VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
               VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR,
           false, "ray scene indices") ||
        !EnsureBuffer(slot.records, static_cast<VkDeviceSize>(recordCount) * sizeof(GeometryRecord),
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "ray scene geometries") ||
        !EnsureBuffer(slot.instances, sizeof(VkAccelerationStructureInstanceKHR),
            VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
                VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR,
            true, "ray scene instance") ||
        !EnsureTextures(slot, static_cast<std::uint32_t>(textures_.size())))
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan ray scene resources (%u geometries) failed", recordCount);
        return false;
    }

    auto *records = static_cast<GeometryRecord *>(slot.records.mapped);
    for(std::uint32_t index = 0; index < recordCount; ++index)
    {
        const Geometry &geometry = geometries_[index];
        records[index] = {geometry.vertexBase, geometry.sceneFirst, geometry.texture, geometry.flags,
            geometry.alphaRef, geometry.baseAlpha, geometry.colorTexture, geometry.baseColor};
    }
    vmaFlushAllocation(device_->Allocator(), slot.records.allocation, 0, VK_WHOLE_SIZE);

    // The casters' index ranges, grouped by source buffer.
    const VkCommandBuffer commands = context.CommandBuffer();
    context.GlobalBarrier(VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT,
        VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT);
    std::vector<std::uint32_t> order(recordCount);
    for(std::uint32_t index = 0; index < recordCount; ++index)
        order[index] = index;
    std::sort(order.begin(), order.end(),
        [&](std::uint32_t a, std::uint32_t b) { return geometries_[a].indexBuffer < geometries_[b].indexBuffer; });
    std::vector<VkBufferCopy> regions;
    for(std::size_t begin = 0; begin < order.size();)
    {
        const VkBuffer source = geometries_[order[begin]].indexBuffer;
        regions.clear();
        std::size_t end = begin;
        for(; end < order.size() && geometries_[order[end]].indexBuffer == source; ++end)
        {
            const Geometry &geometry = geometries_[order[end]];
            regions.push_back({static_cast<VkDeviceSize>(geometry.sourceFirst) * sizeof(std::uint32_t),
                static_cast<VkDeviceSize>(geometry.sceneFirst) * sizeof(std::uint32_t),
                static_cast<VkDeviceSize>(geometry.indexCount) * sizeof(std::uint32_t)});
        }
        vkCmdCopyBuffer(commands, source, slot.indices.buffer, static_cast<std::uint32_t>(regions.size()),
            regions.data());
        begin = end;
    }
    context.GlobalBarrier(VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_COPY_BIT,
        VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT,
        VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
        VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_READ_BIT);

    // Bottom level: one geometry per caster range, opaque unless it is a cutout.
    const VkDeviceAddress poses = device_->BufferAddress(slot.pose.buffer);
    const VkDeviceAddress indices = device_->BufferAddress(slot.indices.buffer);
    std::vector<VkAccelerationStructureGeometryKHR> triangles(recordCount);
    std::vector<VkAccelerationStructureBuildRangeInfoKHR> ranges(recordCount);
    std::vector<std::uint32_t> primitives(recordCount);
    for(std::uint32_t index = 0; index < recordCount; ++index)
    {
        const Geometry &geometry = geometries_[index];
        VkAccelerationStructureGeometryKHR &entry = triangles[index];
        entry = {VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR};
        entry.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
        entry.flags = geometry.alphaRef > 0.0f ? 0 : VK_GEOMETRY_OPAQUE_BIT_KHR;
        auto &data = entry.geometry.triangles;
        data = {VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR};
        data.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
        data.vertexData.deviceAddress = poses + geometry.vertexBase * kPoseVertexBytes;
        data.vertexStride = kPoseVertexBytes;
        data.maxVertex = geometry.vertexCount - 1;
        data.indexType = VK_INDEX_TYPE_UINT32;
        data.indexData.deviceAddress = indices + static_cast<VkDeviceAddress>(geometry.sceneFirst) * sizeof(std::uint32_t);
        primitives[index] = geometry.indexCount / 3;
        ranges[index] = {primitives[index], 0, 0, 0};
    }
    VkAccelerationStructureBuildGeometryInfoKHR bottom{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR};
    bottom.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
    bottom.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR;
    bottom.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    bottom.geometryCount = recordCount;
    bottom.pGeometries = triangles.data();
    VkAccelerationStructureBuildSizesInfoKHR bottomSizes{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
    vkGetAccelerationStructureBuildSizesKHR(device_->Handle(), VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
        &bottom, primitives.data(), &bottomSizes);

    VkAccelerationStructureGeometryKHR instance{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR};
    instance.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
    instance.geometry.instances = {VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR};
    instance.geometry.instances.data.deviceAddress = device_->BufferAddress(slot.instances.buffer);
    VkAccelerationStructureBuildGeometryInfoKHR top{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR};
    top.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
    top.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
    top.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    top.geometryCount = 1;
    top.pGeometries = &instance;
    const std::uint32_t instanceCount = 1;
    VkAccelerationStructureBuildSizesInfoKHR topSizes{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
    vkGetAccelerationStructureBuildSizesKHR(device_->Handle(), VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &top,
        &instanceCount, &topSizes);

    const VkDeviceSize alignment = device_->Info().accelerationScratchAlignment;
    const VkDeviceSize scratchBytes = std::max(bottomSizes.buildScratchSize, topSizes.buildScratchSize) + alignment;
    if(!EnsureStructure(slot.bottom, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
           bottomSizes.accelerationStructureSize, "ray scene casters") ||
        !EnsureStructure(slot.top, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, topSizes.accelerationStructureSize,
            "ray scene") ||
        !EnsureBuffer(slot.scratch, scratchBytes,
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, false,
            "ray scene scratch"))
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan ray scene structures (%u geometries) failed", recordCount);
        return false;
    }
    const VkDeviceAddress scratch = AlignUp(device_->BufferAddress(slot.scratch.buffer), alignment);
    bottom.dstAccelerationStructure = slot.bottom.handle;
    bottom.scratchData.deviceAddress = scratch;
    const VkAccelerationStructureBuildRangeInfoKHR *bottomRanges = ranges.data();
    vkCmdBuildAccelerationStructuresKHR(commands, 1, &bottom, &bottomRanges);
    context.GlobalBarrier(VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
        VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR, VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
        VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR | VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR);

    VkAccelerationStructureInstanceKHR placement{};
    placement.transform.matrix[0][0] = placement.transform.matrix[1][1] = placement.transform.matrix[2][2] = 1.0f;
    placement.mask = 0xFF;
    placement.flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
    placement.accelerationStructureReference = slot.bottom.address;
    std::memcpy(slot.instances.mapped, &placement, sizeof(placement));
    vmaFlushAllocation(device_->Allocator(), slot.instances.allocation, 0, VK_WHOLE_SIZE);
    top.dstAccelerationStructure = slot.top.handle;
    top.scratchData.deviceAddress = scratch;
    const VkAccelerationStructureBuildRangeInfoKHR topRange{1, 0, 0, 0};
    const VkAccelerationStructureBuildRangeInfoKHR *topRanges = &topRange;
    vkCmdBuildAccelerationStructuresKHR(commands, 1, &top, &topRanges);
    context.GlobalBarrier(VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
        VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
        VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR);

    // Cutout textures, in the order AddGeometry numbered them.
    std::vector<VkDescriptorImageInfo> images;
    images.reserve(std::max<std::size_t>(textures_.size(), 1));
    for(const auto &[image, sampler] : textures_)
    {
        context.TransitionForSampling(*image);
        images.push_back({sampler ? sampler : device_->DefaultSampler(), image->View(),
            VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL});
    }
    if(images.empty())
        images.push_back({device_->DefaultSampler(), device_->DefaultTexture(ShaderImageDimension::Image2D).View(),
            VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL});
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = slot.textures;
    write.descriptorCount = static_cast<std::uint32_t>(images.size());
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = images.data();
    vkUpdateDescriptorSets(device_->Handle(), 1, &write, 0, nullptr);

    slot.retireSerial = device_->RecordingSerial();
    built_ = true;
    return true;
}

void VulkanRayScene::Bind(Vulkan::Context &context)
{
    if(!built_ || !current_)
        return;
    Slot &slot = *current_;
    context.SetAccelerationStructure(4, slot.top.handle);
    context.SetStorageBuffer(5, slot.records.buffer, 0, slot.records.size);
    context.SetStorageBuffer(6, slot.pose.buffer, 0, slot.pose.size);
    context.SetStorageBuffer(7, slot.indices.buffer, 0, slot.indices.size);
    context.SetSceneTextures(slot.textures);
    slot.retireSerial = device_->RecordingSerial();
}
} // namespace Priston::Render
