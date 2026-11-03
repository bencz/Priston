#include "render/backends/vulkan/VulkanRain.h"

#include "render/CompiledShaders.h"
#include "render/shared/CompiledShader.h"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace Priston::Render
{
namespace
{
constexpr std::size_t kOcclusionBytes =
    static_cast<std::size_t>(kRainOcclusionCells) * kRainOcclusionCells * sizeof(float);
// Two quads a splash: its ring and its spray.
constexpr int kQuads = std::max(kRainNearDrops + kRainFarDrops, kRainMaxSplashes * 2);

// Both programs read two vec4 a vertex (RainDropVertex, RainSplashVertex).
Vulkan::VertexLayout RainLayout()
{
    static_assert(sizeof(RainDropVertex) == 32 && sizeof(RainSplashVertex) == 32, "rain vertices are two vec4");
    Vulkan::VertexLayout layout;
    layout.bindings.push_back({0, 32, VK_VERTEX_INPUT_RATE_VERTEX});
    layout.attributes = {{0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 16}};
    return layout;
}
} // namespace

VulkanRain::~VulkanRain()
{
    Shutdown();
}

bool VulkanRain::Initialize(Vulkan::Device *device)
{
    Shutdown();
    if(!device || !device->Ready())
        return false;
    device_ = device;
    const std::vector<RainDropVertex> drops = BuildRainDrops();
    std::vector<std::uint32_t> indices(static_cast<std::size_t>(kQuads) * 6);
    for(std::uint32_t quad = 0; quad < static_cast<std::uint32_t>(kQuads); ++quad)
    {
        const std::uint32_t vertex = quad * 4;
        const std::uint32_t corners[6] = {vertex, vertex + 1, vertex + 2, vertex, vertex + 2, vertex + 3};
        std::copy(std::begin(corners), std::end(corners), indices.begin() + quad * 6);
    }
    const std::size_t dropBytes = drops.size() * sizeof(RainDropVertex);
    const std::size_t indexBytes = indices.size() * sizeof(std::uint32_t);
    if(!drops_.Create(*device, CompiledShaders::RainDropVertex, &CompiledShaders::RainDropFragment, RainLayout()) ||
        !splashes_.Create(*device, CompiledShaders::RainSplashVertex, &CompiledShaders::RainSplashFragment, RainLayout()) ||
        !device->CreateBuffer(dropVertices_, dropBytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            false, "rain drops") ||
        !device->CreateBuffer(indices_, indexBytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            false, "rain quads"))
    {
        Shutdown();
        return false;
    }
    device->Immediate().UploadBuffer(dropVertices_.buffer, 0, drops.data(), dropBytes);
    device->Immediate().UploadBuffer(indices_.buffer, 0, indices.data(), indexBytes);
    return true;
}

void VulkanRain::Shutdown()
{
    if(device_)
    {
        for(OcclusionCopy &copy : occlusion_)
        {
            const VkDevice handle = device_->Handle();
            const VkBufferView view = copy.view;
            device_->DestroyLater([handle, view] {
                if(view)
                    vkDestroyBufferView(handle, view, nullptr);
            });
            device_->DestroyBuffer(copy.buffer);
        }
        device_->DestroyBuffer(dropVertices_);
        device_->DestroyBuffer(indices_);
    }
    occlusion_.clear();
    currentOcclusion_ = -1;
    occlusionGeneration_ = ~0ull;
    drops_.Destroy();
    splashes_.Destroy();
    device_ = nullptr;
}

void VulkanRain::SetOcclusion(const float *heights, std::uint64_t generation)
{
    if(!device_ || !heights || (generation == occlusionGeneration_ && currentOcclusion_ >= 0))
        return;
    const std::uint64_t completed = device_->CompletedSerial();
    int chosen = -1;
    for(int index = 0; index < static_cast<int>(occlusion_.size()) && chosen < 0; ++index)
        if(index != currentOcclusion_ && occlusion_[index].retireSerial <= completed)
            chosen = index;
    if(chosen < 0)
    {
        OcclusionCopy copy;
        if(!device_->CreateBuffer(copy.buffer, kOcclusionBytes, VK_BUFFER_USAGE_UNIFORM_TEXEL_BUFFER_BIT, true,
               "rain occlusion"))
            return;
        copy.view = device_->CreateBufferView(copy.buffer.buffer, VK_FORMAT_R32_SFLOAT, 0, kOcclusionBytes);
        if(!copy.view)
        {
            device_->DestroyBuffer(copy.buffer);
            return;
        }
        occlusion_.push_back(copy);
        chosen = static_cast<int>(occlusion_.size()) - 1;
    }
    OcclusionCopy &target = occlusion_[chosen];
    std::memcpy(target.buffer.mapped, heights, kOcclusionBytes);
    vmaFlushAllocation(device_->Allocator(), target.buffer.allocation, 0, kOcclusionBytes);
    if(currentOcclusion_ >= 0)
        occlusion_[currentOcclusion_].retireSerial = device_->RecordingSerial();
    currentOcclusion_ = chosen;
    occlusionGeneration_ = generation;
}

void VulkanRain::Draw(Vulkan::Context &context, const RainShaderConstants &constants, const int dropCounts[2],
    const RainSplashVertex *splashes, std::size_t splashVertices, float width, float height)
{
    if(!Ready() || width <= 0.0f || height <= 0.0f)
        return;
    Vulkan::RasterState raster;
    raster.cull = VK_CULL_MODE_NONE;
    raster.depthTest = true;
    raster.depthWrite = false;
    raster.depthCompare = VK_COMPARE_OP_LESS_OR_EQUAL;
    raster.scissor = true;
    Vulkan::BlendState blend;
    blend.enable = true;
    blend.sourceColor = blend.sourceAlpha = VK_BLEND_FACTOR_SRC_ALPHA;
    blend.destinationColor = blend.destinationAlpha = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    context.SetViewport(0.0f, 0.0f, width, height);
    context.SetRaster(raster);
    context.SetBlendAll(blend);
    const VkBufferView occlusion = currentOcclusion_ >= 0 ? occlusion_[currentOcclusion_].view : VK_NULL_HANDLE;
    context.SetTexelBuffer(kVulkanTextureBindingBase, occlusion);
    context.SetIndexBuffer(indices_.buffer, 0, VK_INDEX_TYPE_UINT32);
    if(dropCounts[0] > 0 || dropCounts[1] > 0)
    {
        context.SetProgram(&drops_);
        context.SetUniform(0, &constants, sizeof(constants));
        context.SetVertexBuffer(0, dropVertices_.buffer, 0);
        if(dropCounts[0] > 0)
            context.DrawIndexed(static_cast<std::uint32_t>(std::min(dropCounts[0], kRainNearDrops)) * 6);
        if(dropCounts[1] > 0)
            context.DrawIndexed(static_cast<std::uint32_t>(std::min(dropCounts[1], kRainFarDrops)) * 6,
                static_cast<std::uint32_t>(kRainNearDrops) * 6);
    }
    const std::size_t quads = std::min<std::size_t>(splashVertices / 4, static_cast<std::size_t>(kRainMaxSplashes) * 2);
    if(splashes && quads > 0)
    {
        const std::size_t bytes = quads * 4 * sizeof(RainSplashVertex);
        const Vulkan::UploadRange range = context.AllocateUpload(bytes, 16);
        if(range.data)
        {
            std::memcpy(range.data, splashes, bytes);
            context.SetProgram(&splashes_);
            context.SetUniform(0, &constants, sizeof(constants));
            context.SetVertexBuffer(0, range.buffer, range.offset);
            context.DrawIndexed(static_cast<std::uint32_t>(quads) * 6);
        }
    }
    context.SetTexelBuffer(kVulkanTextureBindingBase, VK_NULL_HANDLE);
}
} // namespace Priston::Render
