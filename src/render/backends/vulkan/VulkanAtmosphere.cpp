#include "render/backends/vulkan/VulkanAtmosphere.h"

#include "core/diagnostics/Log.h"
#include "render/CompiledShaders.h"
#include "render/shared/Atmosphere.h"
#include "render/shared/Clouds.h"

namespace Priston::Render
{
VulkanAtmosphere::~VulkanAtmosphere()
{
    Shutdown();
}

bool VulkanAtmosphere::Initialize(Vulkan::Device *device)
{
    Shutdown();
    if(!device || !device->Ready())
        return false;
    sampler_ = device->Sampler(Vulkan::SamplerDesc{});
    Vulkan::SamplerDesc wrap;
    wrap.addressU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    wrapSampler_ = device->Sampler(wrap);
    Vulkan::SamplerDesc tile;
    tile.addressU = tile.addressV = tile.addressW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    noiseSampler_ = device->Sampler(tile);
    const int sizes[4][2] = {{kAtmosphereTransmittanceWidth, kAtmosphereTransmittanceHeight},
        {kAtmosphereMultipleScatteringSize, kAtmosphereMultipleScatteringSize},
        {kAtmosphereSkyViewWidth, kAtmosphereSkyViewHeight}, {kAtmosphereSkyWidth, kAtmosphereSkyHeight}};
    for(int index = 0; index < 4; ++index)
    {
        Vulkan::ImageDesc desc;
        desc.format = VK_FORMAT_R16G16B16A16_SFLOAT;
        desc.width = static_cast<std::uint32_t>(sizes[index][0]);
        desc.height = static_cast<std::uint32_t>(sizes[index][1]);
        desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        targets_[index] = device->CreateImage(desc, "atmosphere");
    }
    Vulkan::ImageDesc noise;
    noise.width = noise.height = noise.depth = kCloudNoiseSize;
    noise.volume = true;
    noise.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    noise_ = device->CreateImage(noise, "cloud noise");
    if(!sampler_ || !wrapSampler_ || !noiseSampler_ || !targets_[0] || !targets_[1] || !targets_[2] ||
        !targets_[3] || !noise_ ||
        !transmittance_.Create(*device, CompiledShaders::FullscreenVertex,
            &CompiledShaders::AtmosphereTransmittanceFragment) ||
        !multiple_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::AtmosphereMultipleFragment) ||
        !skyView_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::AtmosphereSkyViewFragment) ||
        !sky_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::AtmosphereSkyFragment))
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan atmosphere initialization failed");
        Shutdown();
        return false;
    }
    return true;
}

void VulkanAtmosphere::Shutdown()
{
    for(auto &target : targets_)
        target.reset();
    noise_.reset();
    noiseUploaded_ = false;
    transmittance_.Destroy();
    multiple_.Destroy();
    skyView_.Destroy();
    sky_.Destroy();
    sampler_ = wrapSampler_ = noiseSampler_ = VK_NULL_HANDLE;
    tablesValid_ = false;
}

bool VulkanAtmosphere::Update(Vulkan::Context &context, const AtmosphereShaderConstants &constants,
    bool atmosphereChanged, bool skyViewChanged)
{
    if(!Ready())
        return false;
    if(!noiseUploaded_)
    {
        const auto texels = GenerateCloudNoise(kCloudNoiseSize);
        context.UploadImage(*noise_, 0, 0, texels.data(), texels.size());
        context.TransitionForSampling(*noise_);
        noiseUploaded_ = true;
    }
    const Vulkan::TargetState saved = context.SaveTargets();
    context.SetRaster(Vulkan::RasterState{});
    context.SetBlendAll(Vulkan::BlendState{});
    const auto pass = [&](const Vulkan::Program &program, unsigned int index) {
        AtmosphereShaderConstants passConstants = constants;
        const float width = static_cast<float>(targets_[index]->Desc().width);
        const float height = static_cast<float>(targets_[index]->Desc().height);
        passConstants.targetSize[0] = width;
        passConstants.targetSize[1] = height;
        passConstants.targetSize[2] = 1.0f / width;
        passConstants.targetSize[3] = 1.0f / height;
        context.SetUniform(0, &passConstants, sizeof(passConstants));
        const Vulkan::RenderTarget color{targets_[index].get()};
        context.SetRenderTargets(&color, 1, nullptr);
        context.SetViewport(0.0f, 0.0f, width, height);
        context.SetProgram(&program);
        context.SetTexture(kVulkanTextureBindingBase + 0, index > 0 ? targets_[0].get() : nullptr, sampler_);
        context.SetTexture(kVulkanTextureBindingBase + 1, index > 1 ? targets_[1].get() : nullptr, sampler_);
        context.SetTexture(kVulkanTextureBindingBase + 2, index > 2 ? targets_[2].get() : nullptr, wrapSampler_);
        context.SetTexture(kVulkanTextureBindingBase + 3, index > 2 ? noise_.get() : nullptr, noiseSampler_);
        context.Draw(3);
        context.TransitionForSampling(*targets_[index]);
    };
    if(atmosphereChanged || !tablesValid_)
    {
        pass(transmittance_, 0);
        pass(multiple_, 1);
        tablesValid_ = true;
    }
    if(skyViewChanged)
        pass(skyView_, 2);
    pass(sky_, 3);
    context.UnbindTextures(kVulkanTextureBindingBase + 0, 4);
    context.RestoreTargets(saved);
    return true;
}
} // namespace Priston::Render
