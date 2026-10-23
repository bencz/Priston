#include "render/backends/vulkan/VulkanAtmosphere.h"

#include "core/diagnostics/Log.h"
#include "render/CompiledShaders.h"
#include "render/shared/Atmosphere.h"
#include "render/shared/Clouds.h"

#include <initializer_list>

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
    const int sizes[7][2] = {{kAtmosphereTransmittanceWidth, kAtmosphereTransmittanceHeight},
        {kAtmosphereMultipleScatteringSize, kAtmosphereMultipleScatteringSize},
        {kAtmosphereSkyViewWidth, kAtmosphereSkyViewHeight}, {kAtmosphereCloudsSize, kAtmosphereCloudsSize},
        {kAtmosphereCloudsSize, kAtmosphereCloudsSize}, {kCloudShadowSize, kCloudShadowSize},
        {kAtmosphereCloudsSize, kAtmosphereCloudsSize}};
    for(int index = 0; index < 7; ++index)
    {
        Vulkan::ImageDesc desc;
        desc.format = index == 5 ? VK_FORMAT_R8_UNORM : VK_FORMAT_R16G16B16A16_SFLOAT;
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
        !targets_[3] || !targets_[4] || !targets_[5] || !targets_[6] || !noise_ ||
        !transmittance_.Create(*device, CompiledShaders::FullscreenVertex,
            &CompiledShaders::AtmosphereTransmittanceFragment) ||
        !multiple_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::AtmosphereMultipleFragment) ||
        !skyView_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::AtmosphereSkyViewFragment) ||
        !clouds_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::AtmosphereCloudsFragment) ||
        !cloudMerge_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::AtmosphereCloudMergeFragment) ||
        !cloudShadow_.Create(*device, CompiledShaders::FullscreenVertex,
            &CompiledShaders::AtmosphereCloudShadowFragment))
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
    clouds_.Destroy();
    cloudMerge_.Destroy();
    cloudShadow_.Destroy();
    current_ = 0;
    sampler_ = wrapSampler_ = noiseSampler_ = VK_NULL_HANDLE;
    tablesValid_ = false;
}

bool VulkanAtmosphere::Update(Vulkan::Context &context, const AtmosphereShaderConstants &constants,
    bool atmosphereChanged, bool skyViewChanged, bool renderClouds)
{
    if(!Ready())
        return false;
    if(!noiseUploaded_)
    {
        const auto texels = GenerateCloudNoise(kCloudNoiseSize);
        context.UploadImage(*noise_, 0, 0, texels.data(), texels.size());
        context.TransitionForSampling(*noise_);
        // The first merge reads the other image as its (unused) history.
        context.TransitionForSampling(*targets_[3]);
        context.TransitionForSampling(*targets_[4]);
        noiseUploaded_ = true;
    }
    const Vulkan::TargetState saved = context.SaveTargets();
    context.SetRaster(Vulkan::RasterState{});
    context.SetBlendAll(Vulkan::BlendState{});
    // Each pass reads the tables before its own, the cloud passes the sky view
    // and the noise; the merge, writing one cloud image, reads the other as
    // history and the march's texels. viewport limits the march to the frame's.
    const auto pass = [&](const Vulkan::Program &program, unsigned int index, float viewportWidth = 0.0f,
        float viewportHeight = 0.0f) {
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
        context.SetViewport(0.0f, 0.0f, viewportWidth > 0.0f ? viewportWidth : width,
            viewportHeight > 0.0f ? viewportHeight : height);
        context.SetProgram(&program);
        context.SetTexture(kVulkanTextureBindingBase + 0, index > 0 ? targets_[0].get() : nullptr, sampler_);
        context.SetTexture(kVulkanTextureBindingBase + 1, index > 1 ? targets_[1].get() : nullptr, sampler_);
        const bool merge = index == 3 || index == 4;
        context.SetTexture(kVulkanTextureBindingBase + 2, index > 2 ? targets_[2].get() : nullptr, wrapSampler_);
        context.SetTexture(kVulkanTextureBindingBase + 3, index > 2 ? noise_.get() : nullptr, noiseSampler_);
        context.SetTexture(kVulkanTextureBindingBase + 4, merge ? targets_[7 - index].get() : nullptr, sampler_);
        context.SetTexture(kVulkanTextureBindingBase + 5, merge ? targets_[6].get() : nullptr, sampler_);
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
    if(renderClouds)
    {
        const bool refresh = constants.cloudOffset[3] > 0.5f;
        constexpr float size = static_cast<float>(kAtmosphereCloudsSize);
        pass(clouds_, 6, refresh ? size : size / 8.0f, refresh ? size : size / 4.0f);
        current_ = 1 - current_;
        pass(cloudMerge_, 3 + current_);
        pass(cloudShadow_, 5);
    }
    context.UnbindTextures(kVulkanTextureBindingBase + 0, 6);
    context.RestoreTargets(saved);
    return true;
}
} // namespace Priston::Render
