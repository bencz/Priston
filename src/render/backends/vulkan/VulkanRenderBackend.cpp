#include "render/backends/vulkan/VulkanRenderBackend.h"

#include <algorithm>

#include "core/diagnostics/Log.h"
#include "presentation/PresentationSettings.h"

namespace Priston::Render
{
VulkanRenderBackend::~VulkanRenderBackend()
{
    Shutdown();
}

bool VulkanRenderBackend::Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync,
    unsigned int)
{
    if(!window || width <= 0 || height <= 0)
        return false;
    Shutdown();
    if(!device_.Initialize(window, width, height, vsync,
        Priston::Presentation::CurrentDeveloperSettings().vulkanValidation,
        Priston::Presentation::CurrentDeveloperSettings().shaderStatistics))
        return false;
    const VkFormatFeatureFlags2 depthFeatures = VK_FORMAT_FEATURE_2_DEPTH_STENCIL_ATTACHMENT_BIT |
        VK_FORMAT_FEATURE_2_TRANSFER_DST_BIT;
    depthFormat_ = device_.FormatSupports(VK_FORMAT_D24_UNORM_S8_UINT, depthFeatures) ? VK_FORMAT_D24_UNORM_S8_UINT :
        VK_FORMAT_D32_SFLOAT_S8_UINT;
    if(!CreateDepth())
    {
        Shutdown();
        return false;
    }
    Log::getInstance()->output(LOG_DEBUG, "Vulkan presentation: %dx%d vsync=%d tearing=%d mailbox=%d",
        device_.Width(), device_.Height(), vsync ? 1 : 0, device_.Info().tearing ? 1 : 0,
        device_.Info().mailbox ? 1 : 0);
    return true;
}

bool VulkanRenderBackend::CreateDepth()
{
    Vulkan::ImageDesc desc;
    desc.format = depthFormat_;
    desc.width = static_cast<std::uint32_t>(std::max(1, device_.Width()));
    desc.height = static_cast<std::uint32_t>(std::max(1, device_.Height()));
    desc.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    depth_ = device_.CreateImage(desc, "back buffer depth");
    return depth_ != nullptr;
}

void VulkanRenderBackend::Shutdown()
{
    depth_.reset();
    device_.Shutdown();
}

bool VulkanRenderBackend::Resize(int width, int height)
{
    if(width <= 0 || height <= 0 || !device_.Ready() || !device_.Resize(width, height))
        return false;
    depth_.reset();
    return CreateDepth();
}

bool VulkanRenderBackend::BeginFrame()
{
    if(!device_.Ready() || !depth_ || !device_.BeginFrame())
        return false;
    if(depth_->Desc().width != static_cast<std::uint32_t>(device_.Width()) ||
        depth_->Desc().height != static_cast<std::uint32_t>(device_.Height()))
    {
        depth_.reset();
        if(!CreateDepth())
            return false;
    }
    Vulkan::Context &context = device_.Immediate();
    context.SetRenderTarget(device_.BackBuffer(), depth_.get());
    context.SetViewport(0.0f, 0.0f, static_cast<float>(device_.Width()), static_cast<float>(device_.Height()));
    SetScissorRect(false, 0, 0, device_.Width(), device_.Height());
    return true;
}

void VulkanRenderBackend::Clear(float r, float g, float b, float a)
{
    if(!device_.Ready())
        return;
    Vulkan::Context &context = device_.Immediate();
    const float color[4] = {r, g, b, a};
    if(Vulkan::Image *back = device_.BackBuffer())
        context.ClearImage(*back, color);
    if(depth_)
        context.ClearDepthImage(*depth_, 1.0f, 0);
}

void VulkanRenderBackend::ClearDepth()
{
    // Depth-only clear (color intact), so a follow-up portrait pass sits on top
    // of everything already drawn this frame.
    if(device_.Ready() && depth_)
        device_.Immediate().ClearDepthImage(*depth_, 1.0f, 0);
}

void VulkanRenderBackend::SetScissorRect(bool enabled, int left, int top, int right, int bottom)
{
    if(!device_.Ready())
        return;
    const int width = device_.Width(), height = device_.Height();
    if(!enabled)
    {
        device_.Immediate().SetScissor(0, 0, width, height);
        return;
    }
    const int clampedLeft = std::clamp(left, 0, width);
    const int clampedTop = std::clamp(top, 0, height);
    const int clampedRight = std::max(clampedLeft, std::min(right, width));
    const int clampedBottom = std::max(clampedTop, std::min(bottom, height));
    device_.Immediate().SetScissor(clampedLeft, clampedTop, clampedRight - clampedLeft, clampedBottom - clampedTop);
}

bool VulkanRenderBackend::EndFrame()
{
    return device_.EndFrame();
}

RenderBackendMetadata VulkanRenderBackend::Metadata() const
{
    RenderBackendMetadata result{"Vulkan", "unverified", "unavailable", SwapInterval()};
    if(!device_.Ready())
        return result;
    result.renderer = device_.Info().renderer;
    result.vendor = device_.Info().vendor;
    result.version = device_.Info().version;
    return result;
}

VideoMemoryStatus VulkanRenderBackend::QueryVideoMemory() const
{
    VideoMemoryStatus status;
    std::uint64_t usage = 0;
    const std::uint64_t budget = device_.VideoMemoryBudget(&usage);
    if(!budget)
        return status;
    status.valid = true;
    status.budget = budget;
    status.usage = usage;
    status.headroom = static_cast<std::int64_t>(budget) - static_cast<std::int64_t>(usage);
    return status;
}

bool VulkanRenderBackend::ReadPresentation(std::vector<unsigned char> &rgba, int &width, int &height)
{
    Vulkan::Image *back = device_.BackBuffer();
    if(!back || !device_.ReadImage(*back, 0, 0, rgba))
        return false;
    width = static_cast<int>(back->Desc().width);
    height = static_cast<int>(back->Desc().height);
    if(back->Desc().format == VK_FORMAT_B8G8R8A8_UNORM || back->Desc().format == VK_FORMAT_B8G8R8A8_SRGB)
        for(std::size_t index = 0; index + 3 < rgba.size(); index += 4)
            std::swap(rgba[index], rgba[index + 2]);
    return true;
}
} // namespace Priston::Render
