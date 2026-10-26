#include "render/backends/vulkan/VulkanPointShadowAtlas.h"

#include "core/diagnostics/Log.h"

#include <algorithm>

namespace Priston::Render
{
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
    desc.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    faces_ = device->CreateImage(desc, "point shadows");
    if(!faces_)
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
    faces_.reset();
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
    context->SetViewport(0.0f, 0.0f, static_cast<float>(resolution_), static_cast<float>(resolution_));
}

void VulkanPointShadowAtlas::BeginFace(Vulkan::Context *context, unsigned int slot, unsigned int face)
{
    if(!passActive_ || slot >= kPointShadowLightCount || face >= kPointShadowFaceCount)
        return;
    Vulkan::RenderTarget target{faces_.get(), 0, PointShadowFaceSlice(slot, face)};
    context->SetRenderTargets(nullptr, 0, &target);
    context->ClearDepth(1.0f);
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
