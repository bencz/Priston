#pragma once

#include "render/profiling/GpuFrameProfiler.h"

namespace Priston::Render
{
inline constexpr std::size_t kGpuQueryFrameRingSize = 16;

// API-independent timestamp scope state. Pending GPU results must be consumed
// before a ring slot can be reused; no method waits or issues a graphics call.
struct GpuQueryFrameState
{
    std::uint64_t frameId = 0;
    std::uint32_t activePassMask = 0;
    std::uint32_t endedPassMask = 0;
    bool pending = false;

    bool Acquire(std::uint64_t id)
    {
        if(pending) return false;
        frameId = id;
        activePassMask = endedPassMask = 0;
        return true;
    }
    bool Begin(GpuProfilePass pass)
    {
        const auto bit = GpuProfilePassBit(pass);
        if(!bit || (activePassMask & bit)) return false;
        activePassMask |= bit;
        return true;
    }
    bool End(GpuProfilePass pass)
    {
        const auto bit = GpuProfilePassBit(pass);
        if(!bit || !(activePassMask & bit) || (endedPassMask & bit)) return false;
        endedPassMask |= bit;
        return true;
    }
    void Submit() { pending = endedPassMask != 0; }
};

inline void StoreGpuTimestamp(GpuFrameProfileSample& sample, std::size_t pass,
    std::uint64_t begin, std::uint64_t end, std::uint64_t frequency)
{
    if(pass >= kGpuProfilePassCount || !frequency || end < begin) return;
    sample.milliseconds[pass] = static_cast<double>(end - begin) * 1000.0 /
        static_cast<double>(frequency);
    sample.validPassMask |= 1u << pass;
}
}
