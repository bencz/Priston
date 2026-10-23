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
    if(!device->Info().fragmentStores)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan volumetric light needs fragment storage writes; it stays off");
        return false;
    }
    Vulkan::SamplerDesc point;
    point.filter = VK_FILTER_NEAREST;
    point.mipmap = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    point_ = device->Sampler(point);
    Vulkan::SamplerDesc linear;
    linear.mipmap = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    linear_ = device->Sampler(linear);
    if(!point_ || !linear_ ||
        !scatter_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::VolumetricScatterFragment) ||
        !resolve_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::VolumetricResolveFragment) ||
        !composite_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::VolumetricFragment))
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
    scatter_.Destroy();
    resolve_.Destroy();
    composite_.Destroy();
    point_ = linear_ = VK_NULL_HANDLE;
}

void VulkanVolumetricLight::ReleaseTargets()
{
    scene_.reset();
    columnTarget_.reset();
    scattering_.reset();
    history_[0].reset();
    history_[1].reset();
    integrated_.reset();
    width_ = height_ = 0;
    columns_ = rows_ = slices_ = 0;
    historyValid_ = false;
}

bool VulkanVolumetricLight::ResizeTargets(Vulkan::Device &device, int width, int height, unsigned int columns,
    unsigned int rows, unsigned int slices)
{
    if(width == width_ && height == height_ && columns == columns_ && rows == rows_ && slices == slices_ && integrated_)
        return true;
    ReleaseTargets();
    Vulkan::ImageDesc desc;
    desc.format = VK_FORMAT_R16G16B16A16_SFLOAT;
    desc.width = static_cast<std::uint32_t>(width);
    desc.height = static_cast<std::uint32_t>(height);
    desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    scene_ = device.CreateImage(desc, "volumetric scene");
    desc.format = VK_FORMAT_R8_UNORM;
    desc.width = columns;
    desc.height = rows;
    desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    columnTarget_ = device.CreateImage(desc, "volumetric columns");
    Vulkan::ImageDesc volume;
    volume.format = VK_FORMAT_R16G16B16A16_SFLOAT;
    volume.width = columns;
    volume.height = rows;
    volume.depth = slices;
    volume.volume = true;
    volume.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    scattering_ = device.CreateImage(volume, "volumetric scattering");
    history_[0] = device.CreateImage(volume, "volumetric history");
    history_[1] = device.CreateImage(volume, "volumetric history");
    integrated_ = device.CreateImage(volume, "volumetric integrated");
    if(!scene_ || !columnTarget_ || !scattering_ || !history_[0] || !history_[1] || !integrated_)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan volumetric light targets %dx%d (grid %ux%ux%u) allocation failed",
            width, height, columns, rows, slices);
        ReleaseTargets();
        return false;
    }
    width_ = width;
    height_ = height;
    columns_ = columns;
    rows_ = rows;
    slices_ = slices;
    return true;
}

Vulkan::Image *VulkanVolumetricLight::Apply(Vulkan::Device *device, Vulkan::Context *context, Vulkan::Image *scene,
    Vulkan::Image *depth, Vulkan::Image *const *cascades, Vulkan::Image *pointShadows, int width, int height,
    VolumetricShaderConstants constants)
{
    const auto columns = static_cast<unsigned int>(constants.grid[0]);
    const auto rows = static_cast<unsigned int>(constants.grid[1]);
    const auto slices = static_cast<unsigned int>(constants.grid[2]);
    if(!Ready() || !device || !context || !scene || !depth || !cascades || !columns || !rows || !slices ||
        !ResizeTargets(*device, width, height, columns, rows, slices))
        return nullptr;
    constants.previous[3] = historyValid_ ? constants.previous[3] : 0.0f;
    const unsigned int write = 1 - historyRead_;
    context->SetRaster(Vulkan::RasterState{});
    context->SetBlendAll(Vulkan::BlendState{});
    context->SetUniform(0, &constants, sizeof(constants));

    // The grid's passes: one fragment per column.
    const Vulkan::RenderTarget columnTarget{columnTarget_.get()};
    context->SetRenderTargets(&columnTarget, 1, nullptr);
    context->SetViewport(0.0f, 0.0f, static_cast<float>(columns), static_cast<float>(rows));
    context->SetProgram(&scatter_);
    for(std::uint32_t cascade = 0; cascade < 3; ++cascade)
        context->SetTexture(kVulkanTextureBindingBase + 3 + cascade, cascades[cascade], point_);
    context->SetTexture(kVulkanTextureBindingBase + 7, pointShadows, point_);
    context->SetStorageImage(kVulkanTextureBindingBase + 8, scattering_.get());
    context->Draw(3);
    context->UnbindTextures(kVulkanTextureBindingBase, 10);
    context->SetProgram(&resolve_);
    context->SetTexture(kVulkanTextureBindingBase + 3, scattering_.get(), point_);
    context->SetTexture(kVulkanTextureBindingBase + 6, history_[historyRead_].get(), linear_);
    context->SetStorageImage(kVulkanTextureBindingBase + 8, history_[write].get());
    context->SetStorageImage(kVulkanTextureBindingBase + 9, integrated_.get());
    context->Draw(3);
    context->UnbindTextures(kVulkanTextureBindingBase, 10);

    // The scene with the light integrated to each pixel's distance.
    const Vulkan::RenderTarget sceneTarget{scene_.get()};
    context->SetRenderTargets(&sceneTarget, 1, nullptr);
    context->SetViewport(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    context->SetProgram(&composite_);
    context->SetTexture(kVulkanTextureBindingBase + 0, scene, point_);
    context->SetTexture(kVulkanTextureBindingBase + 1, depth, point_);
    context->SetTexture(kVulkanTextureBindingBase + 2, integrated_.get(), linear_);
    context->Draw(3);
    context->UnbindTextures(kVulkanTextureBindingBase, 3);
    context->SetRenderTargets(nullptr, 0, nullptr);
    historyRead_ = write;
    historyValid_ = true;
    return scene_.get();
}
} // namespace Priston::Render
