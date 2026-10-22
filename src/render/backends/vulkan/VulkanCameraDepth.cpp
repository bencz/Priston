#include "render/backends/vulkan/VulkanCameraDepth.h"

#include "core/diagnostics/Log.h"
#include "render/shared/CompiledShader.h"

namespace Priston::Render
{
VulkanCameraDepth::~VulkanCameraDepth()
{
    Shutdown();
}

void VulkanCameraDepth::Shutdown()
{
    ReleaseTargets();
    passActive_ = false;
}

void VulkanCameraDepth::ReleaseTargets()
{
    depth_.reset();
    motion_.reset();
    width_ = height_ = 0;
}

bool VulkanCameraDepth::ResizeTargets(Vulkan::Device &device, int width, int height, bool motion)
{
    if(width == width_ && height == height_ && depth_ && (!motion || motion_))
        return true;
    ReleaseTargets();
    Vulkan::ImageDesc desc;
    desc.format = VK_FORMAT_D32_SFLOAT;
    desc.width = static_cast<std::uint32_t>(width);
    desc.height = static_cast<std::uint32_t>(height);
    desc.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    depth_ = device.CreateImage(desc, "camera depth");
    bool created = depth_ != nullptr;
    if(created && motion)
    {
        desc.format = VK_FORMAT_R16G16_SFLOAT;
        desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        motion_ = device.CreateImage(desc, "camera motion");
        created = motion_ != nullptr;
    }
    if(!created)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan camera depth %dx%d allocation failed", width, height);
        ReleaseTargets();
        return false;
    }
    width_ = width;
    height_ = height;
    return true;
}

bool VulkanCameraDepth::Begin(Vulkan::Device *device, Vulkan::Context *context, int width, int height, bool motion)
{
    if(!device || !context || width <= 0 || height <= 0 || passActive_ ||
        !ResizeTargets(*device, width, height, motion))
        return false;
    passActive_ = true;
    saved_ = context->SaveTargets();
    // The occlusion, temporal and reflection passes read these targets at
    // bindings 0-3 and 16-18.
    context->UnbindTextures(kVulkanTextureBindingBase, 4);
    context->UnbindTextures(kVulkanTextureBindingBase + 16, 3);
    const Vulkan::RenderTarget color{motion_.get()};
    const Vulkan::RenderTarget depth{depth_.get()};
    context->SetRenderTargets(motion ? &color : nullptr, motion ? 1u : 0u, &depth);
    context->SetViewport(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    context->ClearDepth(1.0f);
    if(motion)
    {
        const float zero[4] = {};
        context->ClearColor(0, zero);
    }
    return true;
}

void VulkanCameraDepth::End(Vulkan::Context *context)
{
    if(!context || !passActive_)
        return;
    context->RestoreTargets(saved_);
    saved_ = {};
    passActive_ = false;
}
} // namespace Priston::Render
