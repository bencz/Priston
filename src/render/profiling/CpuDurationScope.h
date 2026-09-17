#pragma once
#include <chrono>

namespace Priston::Render::Profiling
{
// Opt-in inclusive duration. A null accumulator performs no clock reads.
class CpuDurationScope
{
    using Clock = std::chrono::steady_clock;
public:
    explicit CpuDurationScope(double* milliseconds) : milliseconds_(milliseconds),
        start_(milliseconds ? Clock::now() : Clock::time_point{}) {}
    ~CpuDurationScope()
    {
        if(milliseconds_)
            *milliseconds_ += std::chrono::duration<double, std::milli>(Clock::now() - start_).count();
    }
    CpuDurationScope(const CpuDurationScope&) = delete;
    CpuDurationScope& operator=(const CpuDurationScope&) = delete;
private:
    double* milliseconds_;
    Clock::time_point start_;
};
}
