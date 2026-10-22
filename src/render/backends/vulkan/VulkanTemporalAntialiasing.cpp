#include "render/backends/vulkan/VulkanTemporalAntialiasing.h"

#include "core/diagnostics/Log.h"
#include "render/CompiledShaders.h"

namespace Priston::Render
{
VulkanTemporalAntialiasing::~VulkanTemporalAntialiasing()
{
    Shutdown();
}

bool VulkanTemporalAntialiasing::Initialize(Vulkan::Device *device)
{
    Shutdown();
    if(!device || !device->Ready())
        return false;
    sampler_ = device->Sampler(Vulkan::SamplerDesc{});
    if(!sampler_ || !program_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::TemporalFragment))
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan temporal antialiasing initialization failed");
        Shutdown();
        return false;
    }
    return true;
}

void VulkanTemporalAntialiasing::Shutdown()
{
    ReleaseTargets();
    program_.Destroy();
    sampler_ = VK_NULL_HANDLE;
}

void VulkanTemporalAntialiasing::ReleaseTargets()
{
    for(auto &history : histories_)
        history.reset();
    width_ = height_ = 0;
    read_ = 0;
}

bool VulkanTemporalAntialiasing::ResizeTargets(Vulkan::Device &device, int width, int height)
{
    if(width == width_ && height == height_ && histories_[1])
        return true;
    ReleaseTargets();
    Vulkan::ImageDesc desc;
    desc.format = VK_FORMAT_R16G16B16A16_SFLOAT;
    desc.width = static_cast<std::uint32_t>(width);
    desc.height = static_cast<std::uint32_t>(height);
    desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
        VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    for(auto &history : histories_)
        history = device.CreateImage(desc, "temporal history");
    if(!histories_[0] || !histories_[1])
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan temporal history %dx%d allocation failed", width, height);
        ReleaseTargets();
        return false;
    }
    // Screen reflections read the previous history before the first resolve.
    const float zero[4] = {};
    for(auto &history : histories_)
        device.Immediate().ClearImage(*history, zero);
    width_ = width;
    height_ = height;
    return true;
}

Vulkan::Image *VulkanTemporalAntialiasing::Resolve(Vulkan::Device *device, Vulkan::Context *context,
    Vulkan::Image *scene, Vulkan::Image *motion, Vulkan::Image *depth, int width, int height,
    const TemporalShaderConstants &constants)
{
    if(!Ready() || !device || !context || !scene || !motion || !depth || !ResizeTargets(*device, width, height))
        return nullptr;
    const int write = 1 - read_;
    context->UnbindTextures(kVulkanTextureBindingBase, 4);
    // Stage draws read the history (17) and camera depth (18).
    context->UnbindTextures(kVulkanTextureBindingBase + 16, 3);
    const Vulkan::RenderTarget color{histories_[write].get()};
    context->SetRenderTargets(&color, 1, nullptr);
    context->SetViewport(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    context->SetUniform(0, &constants, sizeof(constants));
    context->SetProgram(&program_);
    context->SetRaster(Vulkan::RasterState{});
    context->SetBlendAll(Vulkan::BlendState{});
    Vulkan::Image *inputs[4] = {scene, histories_[read_].get(), motion, depth};
    for(std::uint32_t index = 0; index < 4; ++index)
        context->SetTexture(kVulkanTextureBindingBase + index, inputs[index], sampler_);
    context->Draw(3);
    context->UnbindTextures(kVulkanTextureBindingBase, 4);
    context->SetRenderTargets(nullptr, 0, nullptr);
    read_ = write;
    return histories_[read_].get();
}
} // namespace Priston::Render
