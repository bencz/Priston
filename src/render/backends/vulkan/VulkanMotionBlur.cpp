#include "render/backends/vulkan/VulkanMotionBlur.h"

#include "core/diagnostics/Log.h"
#include "render/CompiledShaders.h"

namespace Priston::Render
{
VulkanMotionBlur::~VulkanMotionBlur()
{
    Shutdown();
}

bool VulkanMotionBlur::Initialize(Vulkan::Device *device)
{
    Shutdown();
    if(!device || !device->Ready())
        return false;
    sampler_ = device->Sampler(Vulkan::SamplerDesc{});
    const CompiledShader *passes[kPasses] = {&CompiledShaders::MotionBlurFragment0, &CompiledShaders::MotionBlurFragment1,
        &CompiledShaders::MotionBlurFragment2, &CompiledShaders::MotionBlurFragment3, &CompiledShaders::MotionBlurFragment4};
    bool created = sampler_ != VK_NULL_HANDLE;
    for(unsigned int pass = 0; pass < kPasses && created; ++pass)
        created = programs_[pass].Create(*device, CompiledShaders::FullscreenVertex, passes[pass]);
    if(!created)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan motion blur initialization failed");
        Shutdown();
        return false;
    }
    return true;
}

void VulkanMotionBlur::Shutdown()
{
    ReleaseTargets();
    for(auto &program : programs_)
        program.Destroy();
    sampler_ = VK_NULL_HANDLE;
}

void VulkanMotionBlur::ReleaseTargets()
{
    for(auto &target : targets_)
        target.reset();
    width_ = height_ = tileSize_ = tileWidth_ = tileHeight_ = 0;
}

bool VulkanMotionBlur::ResizeTargets(Vulkan::Device &device, int width, int height, int tileSize)
{
    if(width == width_ && height == height_ && tileSize == tileSize_ && targets_[kPasses - 1])
        return true;
    ReleaseTargets();
    const int tileWidth = (width + tileSize - 1) / tileSize, tileHeight = (height + tileSize - 1) / tileSize;
    bool created = true;
    for(unsigned int index = 0; created && index < kPasses; ++index)
    {
        const bool full = index == 0 || index == kPasses - 1;
        Vulkan::ImageDesc desc;
        desc.format = full ? VK_FORMAT_R16G16B16A16_SFLOAT : VK_FORMAT_R16G16_SFLOAT;
        desc.width = static_cast<std::uint32_t>(full ? width : tileWidth);
        desc.height = static_cast<std::uint32_t>(index == 2 || index == 3 ? tileHeight : height);
        desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        targets_[index] = device.CreateImage(desc, "motion blur");
        created = targets_[index] != nullptr;
    }
    if(!created)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan motion blur targets %dx%d allocation failed", width, height);
        ReleaseTargets();
        return false;
    }
    width_ = width;
    height_ = height;
    tileSize_ = tileSize;
    tileWidth_ = tileWidth;
    tileHeight_ = tileHeight;
    return true;
}

Vulkan::Image *VulkanMotionBlur::Apply(Vulkan::Device *device, Vulkan::Context *context, Vulkan::Image *color,
    Vulkan::Image *motion, Vulkan::Image *depth, int width, int height, int tileSize,
    MotionBlurShaderConstants constants)
{
    if(!Ready() || !device || !context || !color || !motion || !depth || tileSize <= 0 ||
        !ResizeTargets(*device, width, height, tileSize))
        return nullptr;
    context->SetRaster(Vulkan::RasterState{});
    context->SetBlendAll(Vulkan::BlendState{});
    for(unsigned int pass = 0; pass < kPasses; ++pass)
    {
        constants.blurParameters[3] = static_cast<float>(pass);
        context->SetProgram(&programs_[pass]);
        const bool full = pass == 0 || pass == kPasses - 1;
        const Vulkan::RenderTarget target{targets_[pass].get()};
        context->SetRenderTargets(&target, 1, nullptr);
        context->SetViewport(0.0f, 0.0f, static_cast<float>(full ? width_ : tileWidth_),
            static_cast<float>(pass == 2 || pass == 3 ? tileHeight_ : height_));
        context->SetUniform(0, &constants, sizeof(constants));
        Vulkan::Image *inputs[5] = {color, motion, depth, pass >= 2 ? targets_[pass - 1].get() : nullptr,
            pass >= 1 ? targets_[0].get() : nullptr};
        for(std::uint32_t index = 0; index < 5; ++index)
            context->SetTexture(kVulkanTextureBindingBase + index, inputs[index], sampler_);
        context->Draw(3);
    }
    context->UnbindTextures(kVulkanTextureBindingBase, 5);
    context->SetRenderTargets(nullptr, 0, nullptr);
    return targets_[kPasses - 1].get();
}
} // namespace Priston::Render
