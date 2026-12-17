#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

namespace Priston
{
// Millisecond samples of one kind of server work over a reporting window.
class TimingWindow
{
public:
    struct Summary
    {
        std::size_t count = 0;
        double mean = 0, p50 = 0, p95 = 0, p99 = 0, max = 0;
    };

    void Add(double milliseconds) { samples_.push_back(milliseconds); }
    void Clear() { samples_.clear(); }

    // Nearest-rank percentiles of the window's samples.
    Summary Summarize() const
    {
        Summary summary;
        summary.count = samples_.size();
        if(samples_.empty())
            return summary;
        std::vector<double> sorted = samples_;
        std::sort(sorted.begin(), sorted.end());
        double total = 0;
        for(const double sample : sorted)
            total += sample;
        const auto rank = [&sorted](double share) {
            const std::size_t index = static_cast<std::size_t>(share * static_cast<double>(sorted.size()) + 0.999999);
            return sorted[std::clamp<std::size_t>(index, 1, sorted.size()) - 1];
        };
        summary.mean = total / static_cast<double>(sorted.size());
        summary.p50 = rank(0.50);
        summary.p95 = rank(0.95);
        summary.p99 = rank(0.99);
        summary.max = sorted.back();
        return summary;
    }

private:
    std::vector<double> samples_;
};

// The server's tick over a reporting window: how late each tick started against its schedule, the tick's whole work,
// srAutoPlayMain and srAutoTransPlay within it, and each RecvMessage between ticks.
class ServerTickMetrics
{
public:
    enum Kind
    {
        StartDelay,
        Tick,
        AutoPlay,
        TransPlay,
        Message,
        KindCount
    };

    void Add(Kind kind, double milliseconds) { windows_[kind].Add(milliseconds); }

    // One line per kind: count, mean, p50, p95, p99 and max in milliseconds; the windows start over.
    std::string Report(double windowSeconds)
    {
        static constexpr const char *kNames[KindCount] = {"start delay", "tick", "srAutoPlayMain", "srAutoTransPlay",
            "RecvMessage"};
        std::string report;
        char line[192];
        std::snprintf(line, sizeof(line), "Server ticks over %.0f s:", windowSeconds);
        report += line;
        for(int kind = 0; kind < KindCount; ++kind)
        {
            const TimingWindow::Summary summary = windows_[kind].Summarize();
            std::snprintf(line, sizeof(line), "\n  %s: %zu, mean %.3f, p50 %.3f, p95 %.3f, p99 %.3f, max %.3f ms",
                kNames[kind], summary.count, summary.mean, summary.p50, summary.p95, summary.p99, summary.max);
            report += line;
            windows_[kind].Clear();
        }
        return report;
    }

    TimingWindow::Summary Summarize(Kind kind) const { return windows_[kind].Summarize(); }

private:
    std::array<TimingWindow, KindCount> windows_;
};
} // namespace Priston
