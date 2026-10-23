#include "render/backends/vulkan/VulkanAtmosphere.h"

#include "core/diagnostics/Log.h"
#include "render/CompiledShaders.h"
#include "render/shared/Atmosphere.h"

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
    skyViewSampler_ = device->Sampler(wrap);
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
    if(!sampler_ || !skyViewSampler_ || !targets_[0] || !targets_[1] || !targets_[2] ||
        !transmittance_.Create(*device, CompiledShaders::FullscreenVertex,
            &CompiledShaders::AtmosphereTransmittanceFragment) ||
        !multiple_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::AtmosphereMultipleFragment) ||
        !skyView_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::AtmosphereSkyViewFragment))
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
    transmittance_.Destroy();
    multiple_.Destroy();
    skyView_.Destroy();
    sampler_ = skyViewSampler_ = VK_NULL_HANDLE;
    tablesValid_ = false;
}

bool VulkanAtmosphere::Update(Vulkan::Context &context, const AtmosphereShaderConstants &constants,
    bool atmosphereChanged)
{
    if(!Ready())
        return false;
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
        context.Draw(3);
        context.TransitionForSampling(*targets_[index]);
    };
    if(atmosphereChanged || !tablesValid_)
    {
        pass(transmittance_, 0);
        pass(multiple_, 1);
        tablesValid_ = true;
    }
    pass(skyView_, 2);
    context.UnbindTextures(kVulkanTextureBindingBase + 0, 2);
    context.RestoreTargets(saved);
    return true;
}
} // namespace Priston::Render
