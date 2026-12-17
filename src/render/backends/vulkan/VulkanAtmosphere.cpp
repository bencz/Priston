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
    device_ = device;
    sampler_ = device->Sampler(Vulkan::SamplerDesc{});
    Vulkan::SamplerDesc wrap;
    wrap.addressU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    wrapSampler_ = device->Sampler(wrap);
    Vulkan::SamplerDesc tile;
    tile.addressU = tile.addressV = tile.addressW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    noiseSampler_ = device->Sampler(tile);
    const int sizes[3][2] = {{kAtmosphereTransmittanceWidth, kAtmosphereTransmittanceHeight},
        {kAtmosphereMultipleScatteringSize, kAtmosphereMultipleScatteringSize},
        {kAtmosphereSkyViewWidth, kAtmosphereSkyViewHeight}};
    for(int index = 0; index < 3; ++index)
    {
        Vulkan::ImageDesc desc;
        desc.format = VK_FORMAT_R16G16B16A16_SFLOAT;
        desc.width = static_cast<std::uint32_t>(sizes[index][0]);
        desc.height = static_cast<std::uint32_t>(sizes[index][1]);
        desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        targets_[index] = device->CreateImage(desc, "atmosphere");
    }
    Vulkan::ImageDesc shadow;
    shadow.format = VK_FORMAT_R8_UNORM;
    shadow.width = shadow.height = static_cast<std::uint32_t>(kCloudShadowSize);
    shadow.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    targets_[5] = device->CreateImage(shadow, "cloud shadow");
    Vulkan::ImageDesc noise;
    noise.format = VK_FORMAT_R16G16B16A16_SFLOAT;
    noise.width = noise.height = noise.depth = kCloudNoiseSize;
    noise.volume = true;
    noise.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    noise_ = device->CreateImage(noise, "cloud noise");
    Vulkan::ImageDesc coverage;
    coverage.format = VK_FORMAT_R16_SFLOAT;
    coverage.width = coverage.height = kCloudNoiseSize;
    coverage.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    coverage_ = device->CreateImage(coverage, "cloud coverage");
    if(!sampler_ || !wrapSampler_ || !noiseSampler_ || !targets_[0] || !targets_[1] || !targets_[2] ||
        !targets_[5] || !noise_ || !coverage_ ||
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
    coverage_.reset();
    noiseUploaded_ = false;
    transmittance_.Destroy();
    multiple_.Destroy();
    skyView_.Destroy();
    clouds_.Destroy();
    cloudMerge_.Destroy();
    cloudShadow_.Destroy();
    current_ = 0;
    device_ = nullptr;
    sampler_ = wrapSampler_ = noiseSampler_ = VK_NULL_HANDLE;
    tablesValid_ = false;
}

bool VulkanAtmosphere::ResizeClouds(Vulkan::Context &context, CloudImageExtent size)
{
    const auto create = [&](int width, int height) {
        Vulkan::ImageDesc desc;
        desc.format = VK_FORMAT_R16G16B16A16_SFLOAT;
        desc.width = static_cast<std::uint32_t>(width);
        desc.height = static_cast<std::uint32_t>(height);
        desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        return device_->CreateImage(desc, "clouds");
    };
    targets_[3] = create(size.width, size.height);
    targets_[4] = create(size.width, size.height);
    targets_[6] = create(size.width / 2, size.height / 2);
    if(!targets_[3] || !targets_[4] || !targets_[6])
        return false;
    // The first merge reads the other image as its (unused) history.
    context.TransitionForSampling(*targets_[3]);
    context.TransitionForSampling(*targets_[4]);
    current_ = 0;
    return true;
}

bool VulkanAtmosphere::Update(Vulkan::Context &context, const AtmosphereShaderConstants &constants,
    bool atmosphereChanged, bool skyViewChanged, bool renderClouds, bool renderShadow, CloudImageExtent cloudSize)
{
    if(!Ready())
        return false;
    if(!noiseUploaded_)
    {
        const auto texels = GenerateCloudNoise(kCloudNoiseSize);
        context.UploadImage(*noise_, 0, 0, texels.data(), texels.size() * sizeof(texels[0]));
        context.TransitionForSampling(*noise_);
        const auto slice = CloudCoverageSlice(texels, kCloudNoiseSize);
        context.UploadImage(*coverage_, 0, 0, slice.data(), slice.size() * sizeof(slice[0]));
        context.TransitionForSampling(*coverage_);
        noiseUploaded_ = true;
    }
    // The stage samples the clouds from the first frame; they take a new size only when they render (a new sky).
    const bool resized = targets_[3] && (targets_[3]->Desc().width != static_cast<std::uint32_t>(cloudSize.width) ||
        targets_[3]->Desc().height != static_cast<std::uint32_t>(cloudSize.height));
    if((!targets_[3] || (renderClouds && resized)) && !ResizeClouds(context, cloudSize))
        return false;
    const Vulkan::TargetState saved = context.SaveTargets();
    context.SetRaster(Vulkan::RasterState{});
    context.SetBlendAll(Vulkan::BlendState{});
    // Each pass reads the tables before its own, the cloud passes the sky view
    // and the noise; the merge, writing one cloud image, reads the other as
    // history and the march's texels.
    const auto pass = [&](const Vulkan::Program &program, unsigned int index, const AtmosphereShaderConstants &source) {
        AtmosphereShaderConstants passConstants = source;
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
        const bool merge = index == 3 || index == 4;
        context.SetTexture(kVulkanTextureBindingBase + 2, index > 2 ? targets_[2].get() : nullptr, wrapSampler_);
        context.SetTexture(kVulkanTextureBindingBase + 3, index > 2 ? noise_.get() : nullptr, noiseSampler_);
        context.SetTexture(kVulkanTextureBindingBase + 4, merge ? targets_[7 - index].get() : nullptr, wrapSampler_);
        context.SetTexture(kVulkanTextureBindingBase + 5, merge ? targets_[6].get() : nullptr, sampler_);
        context.SetTexture(kVulkanTextureBindingBase + 6, index > 2 ? coverage_.get() : nullptr, noiseSampler_);
        context.Draw(3);
        context.TransitionForSampling(*targets_[index]);
    };
    if(atmosphereChanged || !tablesValid_)
    {
        pass(transmittance_, 0, constants);
        pass(multiple_, 1, constants);
        tablesValid_ = true;
    }
    if(skyViewChanged)
        pass(skyView_, 2, constants);
    if(renderClouds)
    {
        // A new sky marches the four phases in turn; otherwise the frame's.
        const bool refresh = constants.cloudOffset[3] >= 1.0f;
        AtmosphereShaderConstants phase = constants;
        for(unsigned int turn = 0; turn < (refresh ? kCloudUpdatePhases : 1u); ++turn)
        {
            if(refresh)
                phase.cloudOffset[2] = constants.cloudOffset[2] + static_cast<float>(turn);
            pass(clouds_, 6, phase);
            current_ = 1 - current_;
            pass(cloudMerge_, 3 + current_, phase);
        }
        if(renderShadow)
            pass(cloudShadow_, 5, constants);
    }
    context.UnbindTextures(kVulkanTextureBindingBase + 0, 7);
    context.RestoreTargets(saved);
    return true;
}
} // namespace Priston::Render
