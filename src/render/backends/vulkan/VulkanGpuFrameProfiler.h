#pragma once

#include <array>
#include <cstdint>

#include "render/backends/vulkan/VulkanCore.h"
#include "render/profiling/GpuFrameProfiler.h"
#include "render/shared/GpuQueryFrameState.h"

namespace Priston::Render
{
// Timestamp pairs per pass in one query pool per ring frame. Begin and End
// may come from contexts recording in parallel.
class VulkanGpuFrameProfiler
{
  public:
    ~VulkanGpuFrameProfiler() { Shutdown(); }
    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    void BeginFrame(Vulkan::Context *context, std::uint64_t frameId);
    void Begin(Vulkan::Context *context, GpuProfilePass pass);
    void End(Vulkan::Context *context, GpuProfilePass pass);
    void EndFrame(Vulkan::Context *context);
    bool Poll(Vulkan::Context *context, GpuFrameProfileSample *sample);
    bool Ready() const { return ready_; }

  private:
    struct FrameQueries : GpuQueryFrameState
    {
        VkQueryPool pool = VK_NULL_HANDLE;
    };
    void Write(Vulkan::Context &context, std::uint32_t query);

    Vulkan::Device *device_ = nullptr;
    std::array<FrameQueries, kGpuQueryFrameRingSize> frames_{};
    FrameQueries *current_ = nullptr;
    std::mutex mutex_;
    double nanosecondsPerTick_ = 1.0;
    bool ready_ = false;
};
} // namespace Priston::Render
