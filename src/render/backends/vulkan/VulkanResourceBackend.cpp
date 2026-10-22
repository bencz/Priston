#include "render/backends/vulkan/VulkanResourceBackend.h"

#include "core/diagnostics/Log.h"

namespace Priston::Render
{
std::shared_ptr<VulkanSkinnedGeometry> VulkanResourceBackend::UploadSkinned(Device *device,
    const std::vector<SkinnedVertex> &vertices, const std::vector<unsigned int> &indices)
{
    if(!device || vertices.empty() || indices.empty())
        return {};
    auto geometry = std::make_shared<VulkanSkinnedGeometry>(*device);
    const VkDeviceSize vertexBytes = vertices.size() * sizeof(SkinnedVertex);
    const VkDeviceSize indexBytes = indices.size() * sizeof(unsigned int);
    if(!device->CreateBuffer(geometry->vertexStorage, vertexBytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, false,
           "skinned vertices") ||
        !device->CreateBuffer(geometry->indexStorage, indexBytes,
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, "skinned indices"))
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan skinned mesh upload failed");
        return {};
    }
    Vulkan::Context &context = device->Immediate();
    context.UploadBuffer(geometry->vertexStorage.buffer, 0, vertices.data(), vertexBytes);
    context.UploadBuffer(geometry->indexStorage.buffer, 0, indices.data(), indexBytes);
    geometry->vertexBuffer = geometry->vertexStorage.buffer;
    geometry->indexBuffer = geometry->indexStorage.buffer;
    return geometry;
}
} // namespace Priston::Render
