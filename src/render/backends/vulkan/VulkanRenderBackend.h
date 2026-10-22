#pragma once

#include <memory>
#include <vector>

#include "render/backends/RenderBackend.h"
#include "render/backends/vulkan/VulkanCore.h"
#include "render/shared/VideoMemoryBudget.h"

namespace Priston::Render
{
// The window's swap chain and its depth buffer over the Vulkan device. A frame
// records into the device's immediate context with the back buffer bound.
class VulkanRenderBackend : public IRenderBackend
{
  public:
    VulkanRenderBackend() = default;
    ~VulkanRenderBackend() override;

    bool Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync,
        unsigned int multisampleLimit = 8) override;
    void Shutdown() override;
    bool Resize(int width, int height) override;

    bool BeginFrame() override;
    int SwapInterval() const { return device_.VSync() ? 1 : 0; }
    // Applies from the next frame (the swap chain changes its present mode).
    void SetVSync(bool vsync) { device_.SetVSync(vsync); }
    // Time the last BeginFrame waited for an earlier frame or the swap chain.
    double FrameWaitMilliseconds() const { return device_.FrameWaitMilliseconds(); }
    RenderBackendMetadata Metadata() const;
    void Clear(float r, float g, float b, float a) override;
    void ClearDepth() override;
    void SetScissorRect(bool enabled, int left, int top, int right, int bottom) override;
    bool EndFrame() override;

    Vulkan::Device *Device() { return &device_; }
    Vulkan::Context *Context() { return device_.Ready() ? &device_.Immediate() : nullptr; }
    // The acquired swap-chain image and the back buffer's depth; null outside a frame.
    Vulkan::Image *BackBufferView() { return device_.BackBuffer(); }
    Vulkan::Image *BackBufferDepth() { return depth_.get(); }
    // The device's local video memory budget and this process's usage.
    VideoMemoryStatus QueryVideoMemory() const;
    // RGBA rows of the back buffer, top row first, during a frame. Stalls the
    // GPU; tests and render evidence only.
    bool ReadPresentation(std::vector<unsigned char> &rgba, int &width, int &height);

  private:
    bool CreateDepth();

    Vulkan::Device device_;
    std::unique_ptr<Vulkan::Image> depth_;
    VkFormat depthFormat_ = VK_FORMAT_D24_UNORM_S8_UINT;
};
} // namespace Priston::Render
