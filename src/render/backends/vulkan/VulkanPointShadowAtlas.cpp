#include "render/backends/vulkan/VulkanPointShadowAtlas.h"

#include "core/diagnostics/Log.h"
#include "render/CompiledShaders.h"
#include "render/shared/PassConstants.h"

#include <algorithm>

namespace Priston::Render
{
namespace
{
constexpr std::uint32_t kRestoreConstantBinding = 3;
constexpr std::uint32_t kRestoreDepthBinding = kVulkanTextureBindingBase + 12;
} // namespace

VulkanPointShadowAtlas::~VulkanPointShadowAtlas()
{
    Shutdown();
}

bool VulkanPointShadowAtlas::Initialize(Vulkan::Device *device, int resolution)
{
    Shutdown();
    if(!device || !device->Ready())
        return false;
    resolution_ = std::max(64, resolution);
    Vulkan::ImageDesc desc;
    desc.format = VK_FORMAT_D32_SFLOAT;
    desc.width = desc.height = static_cast<std::uint32_t>(resolution_);
    desc.layers = kSliceCount;
    desc.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    bool created = restore_.Create(*device, CompiledShaders::PointShadowRestoreVertex,
        &CompiledShaders::PointShadowRestoreFragment);
    for(unsigned int layer = 0; created && layer < LayerCount; ++layer)
    {
        layers_[layer] = device->CreateImage(desc, layer == Composed ? "point shadows" : "point shadows static");
        created = layers_[layer] != nullptr;
    }
    if(!created)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan point shadow atlas allocation failed");
        Shutdown();
        return false;
    }
    ready_ = true;
    Log::getInstance()->output(LOG_DEBUG, "Vulkan point shadow atlas: face=%d slices=%u", resolution_, kSliceCount);
    return true;
}

void VulkanPointShadowAtlas::Shutdown()
{
    for(auto &layer : layers_)
        layer.reset();
    restore_.Destroy();
    ready_ = false;
    resolution_ = 0;
    passActive_ = false;
}

void VulkanPointShadowAtlas::BeginPass(Vulkan::Context *context)
{
    if(!ready_ || !context || passActive_)
        return;
    passActive_ = true;
    saved_ = context->SaveTargets();
    context->UnbindTextures(kVulkanTextureBindingBase + 8, kDirectionalShadowCascadeCount + 1);
    context->UnbindTextures(kVulkanTextureBindingBase + 21, 1);
    context->SetViewport(0.0f, 0.0f, static_cast<float>(resolution_), static_cast<float>(resolution_));
}

void VulkanPointShadowAtlas::BeginStaticFace(Vulkan::Context *context, unsigned int slot, unsigned int face)
{
    if(!passActive_ || slot >= kPointShadowLightCount || face >= kPointShadowFaceCount)
        return;
    Vulkan::RenderTarget target{layers_[Static].get(), 0, PointShadowFaceSlice(slot, face)};
    context->SetRenderTargets(nullptr, 0, &target);
    context->ClearDepth(1.0f);
}

void VulkanPointShadowAtlas::CopyStaticFace(Vulkan::Context *context, unsigned int slot, unsigned int face)
{
    if(!passActive_ || slot >= kPointShadowLightCount || face >= kPointShadowFaceCount)
        return;
    const std::uint32_t slice = PointShadowFaceSlice(slot, face);
    context->SetRenderTargets(nullptr, 0, nullptr);
    context->CopyImage(*layers_[Static], 0, slice, *layers_[Composed], 0, slice);
}

void VulkanPointShadowAtlas::RestoreStaticRect(Vulkan::Context *context, unsigned int slot, unsigned int face,
    const PointShadowRect &rect)
{
    if(!passActive_ || slot >= kPointShadowLightCount || face >= kPointShadowFaceCount || rect.Empty())
        return;
    const PointShadowRestoreConstants constants = {{rect.minimum[0], rect.minimum[1], rect.maximum[0],
        rect.maximum[1]}, {PointShadowFaceSlice(slot, face), 0, 0, 0}};
    Vulkan::RenderTarget target{layers_[Composed].get(), 0, PointShadowFaceSlice(slot, face)};
    context->SetRenderTargets(nullptr, 0, &target);
    Vulkan::RasterState raster;
    raster.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    raster.depthTest = raster.depthWrite = true;
    raster.depthCompare = VK_COMPARE_OP_ALWAYS;
    context->SetProgram(&restore_);
    context->SetRaster(raster);
    context->SetUniform(kRestoreConstantBinding, &constants, sizeof(constants));
    context->SetTexture(kRestoreDepthBinding, layers_[Static].get(), VK_NULL_HANDLE);
    context->Draw(4);
    context->UnbindTextures(kRestoreDepthBinding, 1);
}

void VulkanPointShadowAtlas::BindComposedFace(Vulkan::Context *context, unsigned int slot, unsigned int face)
{
    if(!passActive_ || slot >= kPointShadowLightCount || face >= kPointShadowFaceCount)
        return;
    Vulkan::RenderTarget target{layers_[Composed].get(), 0, PointShadowFaceSlice(slot, face)};
    context->SetRenderTargets(nullptr, 0, &target);
}

void VulkanPointShadowAtlas::EndPass(Vulkan::Context *context)
{
    if(!passActive_ || !context)
        return;
    context->RestoreTargets(saved_);
    saved_ = {};
    passActive_ = false;
}
} // namespace Priston::Render
