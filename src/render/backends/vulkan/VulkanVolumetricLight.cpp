#include "render/backends/vulkan/VulkanVolumetricLight.h"

#include "core/diagnostics/Log.h"
#include "render/CompiledShaders.h"

namespace Priston::Render
{
VulkanVolumetricLight::~VulkanVolumetricLight()
{
    Shutdown();
}

bool VulkanVolumetricLight::Initialize(Vulkan::Device *device)
{
    Shutdown();
    if(!device || !device->Ready())
        return false;
    Vulkan::SamplerDesc point;
    point.filter = VK_FILTER_NEAREST;
    point.mipmap = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sampler_ = device->Sampler(point);
    if(!sampler_ || !program_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::VolumetricFragment))
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan volumetric light initialization failed");
        Shutdown();
        return false;
    }
    return true;
}

void VulkanVolumetricLight::Shutdown()
{
    ReleaseTargets();
    program_.Destroy();
    sampler_ = VK_NULL_HANDLE;
}

void VulkanVolumetricLight::ReleaseTargets()
{
    for(auto &target : targets_)
        target.reset();
    width_ = height_ = 0;
    historyValid_ = false;
}

bool VulkanVolumetricLight::ResizeTargets(Vulkan::Device &device, int width, int height)
{
    if(width == width_ && height == height_ && targets_[3])
        return true;
    ReleaseTargets();
    bool created = true;
    for(unsigned int index = 0; created && index < 4; ++index)
    {
        Vulkan::ImageDesc desc;
        desc.format = VK_FORMAT_R16G16B16A16_SFLOAT;
        desc.width = static_cast<std::uint32_t>(index != 1 ? (width + 1) / 2 : width);
        desc.height = static_cast<std::uint32_t>(index != 1 ? (height + 1) / 2 : height);
        desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        targets_[index] = device.CreateImage(desc, "volumetric light");
        created = targets_[index] != nullptr;
    }
    if(!created)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan volumetric light targets %dx%d allocation failed", width, height);
        ReleaseTargets();
        return false;
    }
    width_ = width;
    height_ = height;
    return true;
}

Vulkan::Image *VulkanVolumetricLight::Apply(Vulkan::Device *device, Vulkan::Context *context, Vulkan::Image *scene,
    Vulkan::Image *depth, Vulkan::Image *const *cascades, int width, int height, VolumetricShaderConstants constants)
{
    if(!Ready() || !device || !context || !scene || !depth || !cascades || !ResizeTargets(*device, width, height))
        return nullptr;
    context->SetProgram(&program_);
    context->SetRaster(Vulkan::RasterState{});
    context->SetBlendAll(Vulkan::BlendState{});
    constants.temporal[0] = historyValid_ ? constants.temporal[0] : 0.0f;
    const unsigned int write = historyRead_ == 2 ? 3 : 2;
    // March, accumulate into the history, compose from it.
    const struct { float pass; unsigned int target, scattering, history; } steps[3] = {
        {0.0f, 0, 4, 4}, {2.0f, write, 0, historyRead_}, {1.0f, 1, write, 4}};
    for(const auto &step : steps)
    {
        constants.camera[3] = step.pass;
        const Vulkan::RenderTarget target{targets_[step.target].get()};
        context->SetRenderTargets(&target, 1, nullptr);
        context->SetViewport(0.0f, 0.0f, static_cast<float>(step.target != 1 ? (width + 1) / 2 : width),
            static_cast<float>(step.target != 1 ? (height + 1) / 2 : height));
        context->SetUniform(0, &constants, sizeof(constants));
        Vulkan::Image *inputs[7] = {scene, depth, step.scattering < 4 ? targets_[step.scattering].get() : nullptr,
            cascades[0], cascades[1], cascades[2], step.history < 4 ? targets_[step.history].get() : nullptr};
        for(std::uint32_t index = 0; index < 7; ++index)
            context->SetTexture(kVulkanTextureBindingBase + index, inputs[index], sampler_);
        context->Draw(3);
    }
    historyRead_ = write;
    historyValid_ = true;
    context->UnbindTextures(kVulkanTextureBindingBase, 7);
    context->SetRenderTargets(nullptr, 0, nullptr);
    return targets_[1].get();
}
} // namespace Priston::Render
