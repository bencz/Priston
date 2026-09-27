#pragma once

#include <algorithm>
#include <cstdint>

namespace Priston::Render
{
// Video memory available to this process. Direct3D reports the operating
// system's budget and this process's usage; OpenGL drivers report free memory
// and cumulative evictions where their extension exists.
struct VideoMemoryStatus
{
    bool valid = false;
    // Bytes this process may still allocate before the system starts evicting.
    std::int64_t headroom = 0;
    // For display; zero when unknown.
    std::uint64_t usage = 0, budget = 0;
    // Cumulative evictions, when the driver reports them.
    std::uint64_t evictions = 0;
};

// Scene multisample cap under memory pressure. The first observation picks the
// largest count up to the limit whose scene targets fit with a reserve. Over
// budget (or after a new eviction) it halves the cap at most once a second,
// freeing half the scene color and depth; with room for the next count plus a
// reserve for ten seconds it doubles it again, up to the limit. The hysteresis
// keeps a fluctuating budget from reallocating the scene every frame.
class SceneSampleGovernor
{
public:
    static constexpr double kStepDownInterval = 1.0;
    static constexpr double kStepUpDelay = 10.0;
    static constexpr std::int64_t kMinimumReserve = 64ll * 1024 * 1024;

    // bytesPerSample: scene color and depth bytes of one sample at the current size.
    unsigned Update(const VideoMemoryStatus &status, std::uint64_t bytesPerSample, unsigned limit, double seconds)
    {
        limit = std::max(limit, 1u);
        if (!status.valid)
            return cap_ = limit;
        const bool evicted = observed_ && status.evictions > evictions_;
        evictions_ = status.evictions;
        observed_ = true;
        const auto scene = [&](unsigned samples) { return static_cast<std::int64_t>(bytesPerSample * samples); };
        if (cap_ == 0)
        {
            cap_ = limit;
            while (cap_ > 1 && status.headroom < scene(cap_) + kMinimumReserve)
                cap_ /= 2;
            lastChange_ = seconds;
            return cap_;
        }
        if (cap_ > limit)
            return Changed(limit, seconds);
        if (status.headroom < 0 || evicted)
        {
            comfortableSince_ = -1.0;
            if (cap_ > 1 && seconds - lastChange_ >= kStepDownInterval)
                return Changed(cap_ / 2, seconds);
            return cap_;
        }
        if (cap_ >= limit)
            return cap_;
        const auto extra = scene(cap_);
        if (status.headroom < extra + std::max(kMinimumReserve, extra / 2))
        {
            comfortableSince_ = -1.0;
            return cap_;
        }
        if (comfortableSince_ < 0.0)
            comfortableSince_ = seconds;
        if (seconds - comfortableSince_ >= kStepUpDelay && seconds - lastChange_ >= kStepUpDelay)
            return Changed(std::min(cap_ * 2, limit), seconds);
        return cap_;
    }

private:
    unsigned Changed(unsigned samples, double seconds)
    {
        cap_ = samples;
        lastChange_ = seconds;
        comfortableSince_ = -1.0;
        return samples;
    }

    unsigned cap_ = 0;
    double lastChange_ = -1.0e9;
    double comfortableSince_ = -1.0;
    std::uint64_t evictions_ = 0;
    bool observed_ = false;
};
} // namespace Priston::Render
