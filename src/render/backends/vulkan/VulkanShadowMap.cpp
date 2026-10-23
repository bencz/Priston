#include "render/backends/vulkan/VulkanShadowMap.h"

#include <algorithm>
#include <cstring>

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
        desc.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
            VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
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
    passActive_ = {};
    saved_ = {};
}

void VulkanShadowMap::BeginCascade(Vulkan::Context *context, unsigned int cascade)
{
    if(!ready_ || !context || cascade >= kDirectionalShadowCascadeCount)
        return;
    const unsigned int slot = context->Slot();
    if(!passActive_[slot])
    {
        passActive_[slot] = true;
        saved_[slot] = context->SaveTargets();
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
    if(!ready_ || !context || !passActive_[context->Slot()])
        return;
    const unsigned int slot = context->Slot();
    context->RestoreTargets(saved_[slot]);
    saved_[slot] = {};
    passActive_[slot] = false;
}
bool VulkanShadowMap::ReadDepth(Vulkan::Context *context, unsigned int cascade, std::vector<float> &depth,
    int &size) const
{
    if(!ready_ || !context || cascade >= kDirectionalShadowCascadeCount || !depth_[cascade])
        return false;
    std::vector<unsigned char> bytes;
    if(!context->Owner().ReadImage(*depth_[cascade], 0, 0, bytes))
        return false;
    size = resolutions_[cascade];
    depth.resize(bytes.size() / sizeof(float));
    std::memcpy(depth.data(), bytes.data(), depth.size() * sizeof(float));
    return depth.size() == static_cast<std::size_t>(size) * size;
}
} // namespace Priston::Render
