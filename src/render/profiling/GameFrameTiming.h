#pragma once

#include <chrono>
#include <cstdlib>

namespace Priston::Render::Profiling
{
// Presentation diagnostics only. Never supplies a delta or deadline to the game.
inline bool FrameMetricsRequested()
{
    static const bool enabled = [] {
        const char* path = std::getenv("PRISTON_FRAME_METRICS");
        return path && *path;
    }();
    return enabled;
}

inline thread_local double pendingSimulationMs = 0.0;

class SimulationTimingScope
{
public:
    SimulationTimingScope() : enabled_(FrameMetricsRequested())
    {
        if (enabled_) start_ = std::chrono::steady_clock::now();
    }
    ~SimulationTimingScope()
    {
        if (enabled_)
            pendingSimulationMs += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - start_).count();
    }
private:
    bool enabled_;
    std::chrono::steady_clock::time_point start_{};
};

inline double ConsumeSimulationTime()
{
    const double elapsed = pendingSimulationMs;
    pendingSimulationMs = 0.0;
    return elapsed;
}
}
