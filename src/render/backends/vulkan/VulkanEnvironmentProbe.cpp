#include "render/backends/vulkan/VulkanEnvironmentProbe.h"

#include "core/diagnostics/Log.h"
#include "render/CompiledShaders.h"
#include "render/shared/PassConstants.h"

namespace Priston::Render
{
namespace
{
// The stage draws read the probes at bindings 12-15.
constexpr std::uint32_t kProbeBindings = kVulkanTextureBindingBase + 12;
} // namespace

std::unique_ptr<Vulkan::Image> VulkanEnvironmentProbe::CreateCube(Vulkan::Device &device, int size, unsigned mips,
    const char *name)
{
    Vulkan::ImageDesc desc;
    desc.format = VK_FORMAT_R16G16B16A16_SFLOAT;
    desc.width = desc.height = static_cast<std::uint32_t>(size);
    desc.mipLevels = mips;
    desc.layers = 6;
    desc.cube = true;
    desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
        VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    return device.CreateImage(desc, name);
}

bool VulkanEnvironmentProbe::Initialize(Vulkan::Device *device, bool depth)
{
    Shutdown();
    if(!device || !device->Ready())
        return false;
    captureMips_ = 1;
    for(int size = kEnvironmentCubeSize; size > 1; size /= 2)
        ++captureMips_;
    capture_ = CreateCube(*device, kEnvironmentCubeSize, captureMips_, "environment capture");
    specular_ = CreateCube(*device, kEnvironmentCubeSize, kEnvironmentSpecularMips, "environment specular");
    irradiance_ = CreateCube(*device, kEnvironmentIrradianceSize, 1, "environment irradiance");
    bool ok = capture_ && specular_ && irradiance_;
    if(ok)
    {
        const auto table = BuildEnvironmentBrdf(kEnvironmentBrdfSize);
        Vulkan::ImageDesc desc;
        desc.format = VK_FORMAT_R16G16B16A16_SFLOAT;
        desc.width = desc.height = kEnvironmentBrdfSize;
        desc.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        brdf_ = device->CreateImage(desc, "environment BRDF");
        ok = brdf_ != nullptr;
        if(ok)
        {
            Vulkan::Context &context = device->Immediate();
            context.UploadImage(*brdf_, 0, 0, table.data(), table.size() * sizeof(std::uint16_t));
            context.TransitionForSampling(*brdf_);
        }
    }
    if(ok)
    {
        sampler_ = device->Sampler(Vulkan::SamplerDesc{});
        ok = sampler_ != VK_NULL_HANDLE;
    }
    if(ok && depth)
    {
        Vulkan::ImageDesc desc;
        desc.format = VK_FORMAT_D32_SFLOAT;
        desc.width = desc.height = kEnvironmentCubeSize;
        desc.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
        depth_ = device->CreateImage(desc, "environment depth");
        ok = depth_ != nullptr;
    }
    ok = ok && program_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::EnvironmentFragment);
    if(!ok)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan environment probe initialization failed; ambient stays uniform");
        Shutdown();
    }
    return ok;
}

void VulkanEnvironmentProbe::Shutdown()
{
    capture_.reset();
    specular_.reset();
    irradiance_.reset();
    brdf_.reset();
    depth_.reset();
    sampler_ = VK_NULL_HANDLE;
    program_.Destroy();
    captureMips_ = 0;
}

void VulkanEnvironmentProbe::BeginCapture(Vulkan::Context *context)
{
    saved_ = context->SaveTargets();
}

void VulkanEnvironmentProbe::BeginFace(Vulkan::Context *context, unsigned face, const float clearColor[4])
{
    context->UnbindTextures(kProbeBindings, 4);
    const Vulkan::RenderTarget color{capture_.get(), 0, face % 6};
    const Vulkan::RenderTarget depth{depth_.get()};
    context->SetRenderTargets(&color, 1, depth_ ? &depth : nullptr);
    if(depth_)
        context->ClearDepth(1.0f);
    context->SetViewport(0.0f, 0.0f, static_cast<float>(kEnvironmentCubeSize), static_cast<float>(kEnvironmentCubeSize));
    context->SetScissor(0, 0, kEnvironmentCubeSize, kEnvironmentCubeSize);
    context->ClearColor(0, clearColor);
}

void VulkanEnvironmentProbe::EndCapture(Vulkan::Context *context)
{
    context->SetRenderTargets(nullptr, 0, nullptr);
    context->RestoreViewport(saved_);
}

void VulkanEnvironmentProbe::Pass(Vulkan::Context &context, Vulkan::Image &target, unsigned mip, int size,
    unsigned face, float roughness, float pass)
{
    const EnvironmentShaderConstants constants{
        {static_cast<float>(face), roughness, static_cast<float>(captureMips_), pass},
        {static_cast<float>(size), static_cast<float>(kEnvironmentCubeSize), 0.0f, 0.0f}};
    const Vulkan::RenderTarget color{&target, mip, face};
    context.SetRenderTargets(&color, 1, nullptr);
    context.SetViewport(0.0f, 0.0f, static_cast<float>(size), static_cast<float>(size));
    context.SetUniform(0, &constants, sizeof(constants));
    context.Draw(3);
}

void VulkanEnvironmentProbe::Filter(Vulkan::Context *context)
{
    for(unsigned step = 0; !FilterStep(context, step); ++step)
    {
    }
}

bool VulkanEnvironmentProbe::FilterStep(Vulkan::Context *context, unsigned step)
{
    context->SetRenderTargets(nullptr, 0, nullptr);
    if(step == 0)
        context->GenerateMips(*capture_);
    context->UnbindTextures(kProbeBindings, 4);
    context->SetProgram(&program_);
    context->SetRaster(Vulkan::RasterState{});
    context->SetBlendAll(Vulkan::BlendState{});
    context->SetTexture(kVulkanTextureBindingBase + 0, capture_.get(), sampler_);
    if(step < kEnvironmentSpecularMips)
    {
        if(step == 0)
            context->TransitionForRendering(*specular_);
        for(unsigned face = 0; face < 6; ++face)
            Pass(*context, *specular_, step, kEnvironmentCubeSize >> step, face,
                static_cast<float>(step) / (kEnvironmentSpecularMips - 1), 0.0f);
    }
    else
    {
        context->TransitionForRendering(*irradiance_);
        for(unsigned face = 0; face < 6; ++face)
            Pass(*context, *irradiance_, 0, kEnvironmentIrradianceSize, face, 0.0f, 1.0f);
    }
    context->UnbindTextures(kVulkanTextureBindingBase + 0, 1);
    context->SetRenderTargets(nullptr, 0, nullptr);
    context->RestoreViewport(saved_);
    return step + 1 >= kFilterSteps;
}
} // namespace Priston::Render
