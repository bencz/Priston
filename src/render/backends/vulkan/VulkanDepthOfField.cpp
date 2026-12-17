#include "render/backends/vulkan/VulkanDepthOfField.h"

#include "core/diagnostics/Log.h"
#include "render/CompiledShaders.h"
#include "render/shared/DepthOfField.h"
#include "render/shared/TemporalAntialiasing.h"

namespace Priston::Render
{
VulkanDepthOfField::~VulkanDepthOfField()
{
    Shutdown();
}

bool VulkanDepthOfField::CreatePrograms(Vulkan::Device &device)
{
    const CompiledShader *passes[kPasses] = {&CompiledShaders::DepthOfFieldFragment0,
        &CompiledShaders::DepthOfFieldFragment1, &CompiledShaders::DepthOfFieldFragment2,
        &CompiledShaders::DepthOfFieldFragment3, &CompiledShaders::DepthOfFieldFragment4,
        &CompiledShaders::DepthOfFieldFragment5};
    for(unsigned int pass = 0; pass < kPasses; ++pass)
        if(!programs_[pass].Create(device, CompiledShaders::FullscreenVertex, passes[pass]))
            return false;
    return true;
}

bool VulkanDepthOfField::Initialize(Vulkan::Device *device)
{
    Shutdown();
    if(!device || !device->Ready())
        return false;
    sampler_ = device->Sampler(Vulkan::SamplerDesc{});
    const std::vector<float> spiral = BuildDepthOfFieldSpiral();
    Vulkan::ImageDesc desc;
    desc.format = VK_FORMAT_R32G32B32A32_SFLOAT;
    desc.width = static_cast<std::uint32_t>(kDepthOfFieldSpiralEntries);
    desc.height = kTemporalJitterPhases;
    desc.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    spiral_ = device->CreateImage(desc, "depth of field spiral");
    if(spiral_)
    {
        Vulkan::Context &context = device->Immediate();
        context.UploadImage(*spiral_, 0, 0, spiral.data(), spiral.size() * sizeof(float));
        context.TransitionForSampling(*spiral_);
    }
    if(!sampler_ || !spiral_ || !CreatePrograms(*device))
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan depth of field initialization failed");
        Shutdown();
        return false;
    }
    return true;
}

void VulkanDepthOfField::Shutdown()
{
    ReleaseTargets();
    for(auto &program : programs_)
        program.Destroy();
    spiral_.reset();
    sampler_ = VK_NULL_HANDLE;
}

std::uint64_t VulkanDepthOfField::TargetTexels() const
{
    std::uint64_t texels = 0;
    for(const auto &size : sizes_)
        texels += std::uint64_t(size[0]) * std::uint64_t(size[1]);
    return texels;
}

void VulkanDepthOfField::ReleaseTargets()
{
    for(unsigned int index = 0; index < kTargets; ++index)
    {
        targets_[index].reset();
        sizes_[index][0] = sizes_[index][1] = 0;
    }
    width_ = height_ = tileSize_ = 0;
}

bool VulkanDepthOfField::ResizeTargets(Vulkan::Device &device, int width, int height, int tileSize)
{
    if(width == width_ && height == height_ && tileSize == tileSize_ && targets_[kTargets - 1])
        return true;
    ReleaseTargets();
    const int halfWidth = (width + 1) / 2, halfHeight = (height + 1) / 2;
    const int tileWidth = (halfWidth + tileSize - 1) / tileSize, tileHeight = (halfHeight + tileSize - 1) / tileSize;
    const int sizes[kTargets][2] = {{halfWidth, halfHeight}, {tileWidth, tileHeight}, {tileWidth, tileHeight},
        {halfWidth, halfHeight}, {halfWidth, halfHeight}};
    bool created = true;
    for(unsigned int index = 0; created && index < kTargets; ++index)
    {
        const bool tiles = index == 1 || index == 2;
        Vulkan::ImageDesc desc;
        desc.format = tiles ? VK_FORMAT_R16G16_SFLOAT : VK_FORMAT_R16G16B16A16_SFLOAT;
        desc.width = static_cast<std::uint32_t>(sizes[index][0]);
        desc.height = static_cast<std::uint32_t>(sizes[index][1]);
        desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        targets_[index] = device.CreateImage(desc, "depth of field");
        created = targets_[index] != nullptr;
    }
    if(!created)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan depth of field targets %dx%d allocation failed", width, height);
        ReleaseTargets();
        return false;
    }
    width_ = width;
    height_ = height;
    tileSize_ = tileSize;
    for(unsigned int index = 0; index < kTargets; ++index)
    {
        sizes_[index][0] = sizes[index][0];
        sizes_[index][1] = sizes[index][1];
    }
    return true;
}

Vulkan::Image *VulkanDepthOfField::Apply(Vulkan::Device *device, Vulkan::Context *context, Vulkan::Image *color,
    Vulkan::Image *depth, int width, int height, int tileSize, DepthOfFieldShaderConstants constants)
{
    if(!Ready() || !device || !context || !color || !depth || tileSize <= 0 ||
        !ResizeTargets(*device, width, height, tileSize))
        return nullptr;
    context->SetRaster(Vulkan::RasterState{});
    context->SetBlendAll(Vulkan::BlendState{});
    // Pass n writes target n: half copy, tile maxima, neighbourhood maxima,
    // background, foreground; the composite blends into the color itself
    // (color * alpha + rgb, its alpha kept).
    for(unsigned int pass = 0; pass < kPasses; ++pass)
    {
        const bool composite = pass == kTargets;
        constants.passParameters[2] = static_cast<float>(pass);
        context->SetProgram(&programs_[pass]);
        const Vulkan::RenderTarget target{composite ? color : targets_[pass].get()};
        context->SetRenderTargets(&target, 1, nullptr);
        context->SetViewport(0.0f, 0.0f, static_cast<float>(composite ? width : sizes_[pass][0]),
            static_cast<float>(composite ? height : sizes_[pass][1]));
        if(composite)
        {
            Vulkan::BlendState blend;
            blend.enable = true;
            blend.sourceColor = VK_BLEND_FACTOR_ONE;
            blend.destinationColor = VK_BLEND_FACTOR_SRC_ALPHA;
            blend.sourceAlpha = VK_BLEND_FACTOR_ZERO;
            blend.destinationAlpha = VK_BLEND_FACTOR_ONE;
            context->SetBlendAll(blend);
        }
        context->SetUniform(0, &constants, sizeof(constants));
        // Inputs by binding: color, depth, half copy, tiles, background, foreground.
        Vulkan::Image *inputs[6] = {composite ? nullptr : color, depth, pass == 0 ? nullptr : targets_[0].get(),
            pass == 2 ? targets_[1].get() : pass == 4 ? targets_[2].get() : nullptr,
            pass == 5 ? targets_[3].get() : nullptr, pass == 5 ? targets_[4].get() : nullptr};
        for(std::uint32_t index = 0; index < 6; ++index)
            context->SetTexture(kVulkanTextureBindingBase + index, inputs[index], sampler_);
        context->SetTexture(kVulkanTextureBindingBase + 6, pass == 3 || pass == 4 ? spiral_.get() : nullptr, sampler_);
        context->Draw(3);
    }
    context->SetBlendAll(Vulkan::BlendState{});
    context->UnbindTextures(kVulkanTextureBindingBase, 7);
    context->SetRenderTargets(nullptr, 0, nullptr);
    return color;
}
} // namespace Priston::Render
