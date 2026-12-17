#include "Server/TickMetrics.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace
{
int failures = 0;

void Require(bool condition, const char *message)
{
    if(!condition)
    {
        std::fprintf(stderr, "%s\n", message);
        ++failures;
    }
}

bool Near(double value, double expected)
{
    return std::fabs(value - expected) < 1e-9;
}
} // namespace

// The server's tick timings: nearest-rank percentiles, the maximum and mean of each kind, one report line per kind,
// and a window that starts over after each report.
int main()
{
    Priston::TimingWindow window;
    Require(window.Summarize().count == 0 && window.Summarize().max == 0, "an empty window has samples");
    for(int sample = 100; sample >= 1; --sample)
        window.Add(sample);
    const auto summary = window.Summarize();
    Require(summary.count == 100 && Near(summary.mean, 50.5) && Near(summary.p50, 50) && Near(summary.p95, 95) &&
        Near(summary.p99, 99) && Near(summary.max, 100), "the percentiles of 1..100 are wrong");
    Priston::TimingWindow single;
    single.Add(7.5);
    Require(Near(single.Summarize().p50, 7.5) && Near(single.Summarize().p99, 7.5), "one sample is not every percentile");

    Priston::ServerTickMetrics metrics;
    metrics.Add(Priston::ServerTickMetrics::Tick, 2.0);
    metrics.Add(Priston::ServerTickMetrics::Tick, 4.0);
    metrics.Add(Priston::ServerTickMetrics::Message, 0.25);
    const std::string report = metrics.Report(60.0);
    Require(report.find("Server ticks over 60 s:") == 0 &&
        report.find("  tick: 2, mean 3.000, p50 2.000, p95 4.000, p99 4.000, max 4.000 ms") != std::string::npos &&
        report.find("  RecvMessage: 1, mean 0.250") != std::string::npos &&
        report.find("  srAutoPlayMain: 0,") != std::string::npos, "the report lines are wrong");
    Require(metrics.Summarize(Priston::ServerTickMetrics::Tick).count == 0, "the window did not start over");
    return failures == 0 ? 0 : 1;
}
