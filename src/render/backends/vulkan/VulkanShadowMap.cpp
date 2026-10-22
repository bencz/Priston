#include "render/backends/vulkan/VulkanShadowMap.h"

#include <algorithm>

#include "core/diagnostics/Log.h"

namespace Priston::Render
{
VulkanShadowMap::~VulkanShadowMap()
{
    Shutdown();
}

bool VulkanShadowMap::Initialize(Vulkan::Device *device,
    const std::array<int, kDirectionalShadowCascadeCount> &resolutions)
{
    Shutdown();
    if(!device || !device->Ready())
        return false;
    for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
    {
        resolutions_[cascade] = std::max(256, resolutions[cascade]);
        Vulkan::ImageDesc desc;
        desc.format = VK_FORMAT_D32_SFLOAT;
        desc.width = desc.height = static_cast<std::uint32_t>(resolutions_[cascade]);
        desc.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        depth_[cascade] = device->CreateImage(desc, "shadow cascade");
        if(!depth_[cascade])
        {
            Log::getInstance()->output(LOG_ERROR, "Vulkan shadow cascade %u allocation failed", cascade);
            Shutdown();
            return false;
        }
        views_[cascade] = depth_[cascade].get();
    }
    ready_ = true;
    Log::getInstance()->output(LOG_DEBUG, "Vulkan shadow targets: sizes=%d/%d/%d", resolutions_[0], resolutions_[1],
        resolutions_[2]);
    return true;
}

void VulkanShadowMap::Shutdown()
{
    for(auto &depth : depth_)
        depth.reset();
    views_ = {};
    ready_ = false;
    resolutions_ = {};
    passActive_ = false;
}

void VulkanShadowMap::BeginCascade(Vulkan::Context *context, unsigned int cascade)
{
    if(!ready_ || !context || cascade >= kDirectionalShadowCascadeCount)
        return;
    if(!passActive_)
    {
        passActive_ = true;
        saved_ = context->SaveTargets();
    }
    context->UnbindTextures(kVulkanTextureBindingBase + 8, kDirectionalShadowCascadeCount + 1);
    Vulkan::RenderTarget target{depth_[cascade].get()};
    context->SetRenderTargets(nullptr, 0, &target);
    context->SetViewport(0.0f, 0.0f, static_cast<float>(resolutions_[cascade]),
        static_cast<float>(resolutions_[cascade]));
    context->ClearDepth(1.0f);
}

void VulkanShadowMap::EndCascades(Vulkan::Context *context)
{
    if(!ready_ || !context || !passActive_)
        return;
    context->RestoreTargets(saved_);
    saved_ = {};
    passActive_ = false;
}
} // namespace Priston::Render
