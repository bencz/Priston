#include "render/backends/vulkan/VulkanAmbientOcclusion.h"

#include "core/diagnostics/Log.h"
#include "render/CompiledShaders.h"

namespace Priston::Render
{
VulkanAmbientOcclusion::~VulkanAmbientOcclusion()
{
    Shutdown();
}

bool VulkanAmbientOcclusion::Initialize(Vulkan::Device *device)
{
    Shutdown();
    if(!device || !device->Ready())
        return false;
    if(!occlusion_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::AmbientOcclusionFragment) ||
        !occlusionIndirect_.Create(*device, CompiledShaders::FullscreenVertex,
            &CompiledShaders::AmbientOcclusionIndirectFragment) ||
        !filter_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::AmbientOcclusionFilterFragment) ||
        !filterIndirect_.Create(*device, CompiledShaders::FullscreenVertex,
            &CompiledShaders::AmbientOcclusionIndirectFilterFragment) ||
        !filterRows_.Create(*device, CompiledShaders::FullscreenVertex,
            &CompiledShaders::AmbientOcclusionRowFilterFragment) ||
        !filterRowsIndirect_.Create(*device, CompiledShaders::FullscreenVertex,
            &CompiledShaders::AmbientOcclusionIndirectRowFilterFragment))
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan ambient occlusion initialization failed");
        Shutdown();
        return false;
    }
    if(device->Info().rayQuery &&
        !occlusionRay_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::AmbientOcclusionRayFragment))
        Log::getInstance()->output(LOG_ERROR, "Vulkan ray-traced ambient occlusion failed; it stays screen-space");
    return true;
}

void VulkanAmbientOcclusion::Shutdown()
{
    ReleaseTargets();
    occlusion_.Destroy();
    occlusionIndirect_.Destroy();
    occlusionRay_.Destroy();
    filter_.Destroy();
    filterIndirect_.Destroy();
    filterRows_.Destroy();
    filterRowsIndirect_.Destroy();
}

void VulkanAmbientOcclusion::ReleaseTargets()
{
    for(auto &target : targets_)
        target.reset();
    halfWidth_ = halfHeight_ = 0;
}

bool VulkanAmbientOcclusion::ResizeTargets(Vulkan::Device &device, int width, int height)
{
    const int halfWidth = (width + 1) / 2, halfHeight = (height + 1) / 2;
    if(halfWidth == halfWidth_ && halfHeight == halfHeight_ && targets_[5])
        return true;
    ReleaseTargets();
    Vulkan::ImageDesc desc;
    desc.format = VK_FORMAT_R16G16B16A16_SFLOAT;
    desc.width = static_cast<std::uint32_t>(halfWidth);
    desc.height = static_cast<std::uint32_t>(halfHeight);
    desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    for(auto &target : targets_)
        target = device.CreateImage(desc, "ambient occlusion");
    if(!targets_[0] || !targets_[1] || !targets_[2] || !targets_[3] || !targets_[4] || !targets_[5])
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan ambient occlusion targets %dx%d allocation failed", halfWidth,
            halfHeight);
        ReleaseTargets();
        return false;
    }
    halfWidth_ = halfWidth;
    halfHeight_ = halfHeight;
    return true;
}

void VulkanAmbientOcclusion::DrawPass(Vulkan::Context &context, const Vulkan::Program &program,
    Vulkan::Image &occlusion, Vulkan::Image *indirect, Vulkan::Image *source, Vulkan::Image *second)
{
    const Vulkan::RenderTarget colors[2] = {{&occlusion}, {indirect}};
    context.SetRenderTargets(colors, indirect ? 2 : 1, nullptr);
    context.SetProgram(&program);
    context.SetTexture(kVulkanTextureBindingBase + 0, source, VK_NULL_HANDLE);
    context.SetTexture(kVulkanTextureBindingBase + 1, second, VK_NULL_HANDLE);
    context.Draw(3);
}

bool VulkanAmbientOcclusion::Resolve(Vulkan::Device *device, Vulkan::Context *context, Vulkan::Image *depth,
    int width, int height, const AmbientOcclusionShaderConstants &constants, Vulkan::Image *previousScene,
    VulkanRayScene *rayScene)
{
    if(!Ready() || !device || !context || !depth || !ResizeTargets(*device, width, height))
        return false;
    const Vulkan::TargetState saved = context->SaveTargets();
    context->UnbindTextures(kVulkanTextureBindingBase + 16, 1);
    context->UnbindTextures(kVulkanTextureBindingBase + 22, 1);
    context->SetUniform(0, &constants, sizeof(constants));
    context->SetRaster(Vulkan::RasterState{});
    context->SetBlendAll(Vulkan::BlendState{});
    context->SetViewport(0.0f, 0.0f, static_cast<float>(halfWidth_), static_cast<float>(halfHeight_));
    const bool traced = rayScene && rayScene->Built() && occlusionRay_.Valid();
    if(traced)
        rayScene->Bind(*context);
    const bool indirect = traced || constants.indirectParameters[0] > 0.5f;
    DrawPass(*context, traced ? occlusionRay_ : indirect ? occlusionIndirect_ : occlusion_, *targets_[0],
        indirect ? targets_[2].get() : nullptr, depth, indirect ? previousScene : nullptr);
    DrawPass(*context, indirect ? filterRowsIndirect_ : filterRows_, *targets_[4], indirect ? targets_[5].get() : nullptr,
        targets_[0].get(), indirect ? targets_[2].get() : nullptr);
    DrawPass(*context, indirect ? filterIndirect_ : filter_, *targets_[1], indirect ? targets_[3].get() : nullptr,
        targets_[4].get(), indirect ? targets_[5].get() : nullptr);
    context->UnbindTextures(kVulkanTextureBindingBase + 0, 2);
    context->RestoreTargets(saved);
    return true;
}
} // namespace Priston::Render
