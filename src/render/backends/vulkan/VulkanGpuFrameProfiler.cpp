#include "render/backends/vulkan/VulkanGpuFrameProfiler.h"

#include <cmath>

namespace Priston::Render
{
bool VulkanGpuFrameProfiler::Initialize(Vulkan::Device *device)
{
    Shutdown();
    if(!device || !device->Ready() || device->Info().limits.timestampPeriod <= 0.0f ||
        !device->Info().limits.timestampComputeAndGraphics)
        return false;
    device_ = device;
    for(FrameQueries &frame : frames_)
    {
        frame.pool = device->CreateQueryPool(VK_QUERY_TYPE_TIMESTAMP, kGpuProfilePassCount * 2);
        if(!frame.pool)
        {
            Shutdown();
            return false;
        }
    }
    nanosecondsPerTick_ = device->Info().limits.timestampPeriod;
    ready_ = true;
    return true;
}

void VulkanGpuFrameProfiler::Shutdown()
{
    if(device_)
        for(FrameQueries &frame : frames_)
            device_->DestroyQueryPool(frame.pool);
    frames_ = {};
    current_ = nullptr;
    device_ = nullptr;
    ready_ = false;
}

void VulkanGpuFrameProfiler::Write(Vulkan::Context &context, std::uint32_t query)
{
    if(context.CommandBuffer())
        vkCmdWriteTimestamp2(context.CommandBuffer(), VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, current_->pool, query);
}

void VulkanGpuFrameProfiler::BeginFrame(Vulkan::Context *context, std::uint64_t frameId)
{
    if(!ready_ || !context)
        return;
    FrameQueries &frame = frames_[frameId % kGpuQueryFrameRingSize];
    if(!frame.Acquire(frameId))
    {
        current_ = nullptr;
        return;
    }
    // The slot's previous results were read (or it never submitted).
    vkResetQueryPool(device_->Handle(), frame.pool, 0, kGpuProfilePassCount * 2);
    current_ = &frame;
}

void VulkanGpuFrameProfiler::Begin(Vulkan::Context *context, GpuProfilePass pass)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if(!current_ || !context || !current_->Begin(pass))
        return;
    Write(*context, static_cast<std::uint32_t>(pass) * 2);
}

void VulkanGpuFrameProfiler::End(Vulkan::Context *context, GpuProfilePass pass)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if(!current_ || !context || !current_->End(pass))
        return;
    Write(*context, static_cast<std::uint32_t>(pass) * 2 + 1);
}

void VulkanGpuFrameProfiler::EndFrame(Vulkan::Context *)
{
    if(current_)
        current_->Submit();
    current_ = nullptr;
}

bool VulkanGpuFrameProfiler::Poll(Vulkan::Context *context, GpuFrameProfileSample *sample)
{
    if(!ready_ || !context || !sample)
        return false;
    for(FrameQueries &frame : frames_)
    {
        if(!frame.pending)
            continue;
        std::array<std::uint64_t, kGpuProfilePassCount> begin{}, end{};
        bool complete = true;
        for(std::size_t pass = 0; pass < kGpuProfilePassCount && complete; ++pass)
            if(frame.endedPassMask & (1u << pass))
                complete = device_->QueryResult(frame.pool, static_cast<std::uint32_t>(pass) * 2, begin[pass]) &&
                    device_->QueryResult(frame.pool, static_cast<std::uint32_t>(pass) * 2 + 1, end[pass]);
        if(!complete)
            continue;
        *sample = {};
        sample->frameId = frame.frameId;
        // Ticks become nanoseconds so the period need not be an integer frequency.
        for(std::size_t pass = 0; pass < kGpuProfilePassCount; ++pass)
            if((frame.endedPassMask & (1u << pass)) && end[pass] >= begin[pass])
                StoreGpuTimestamp(*sample, pass, 0,
                    static_cast<std::uint64_t>(std::llround(static_cast<double>(end[pass] - begin[pass]) *
                        nanosecondsPerTick_)),
                    1000000000ull);
        frame.pending = false;
        return true;
    }
    return false;
}
} // namespace Priston::Render
