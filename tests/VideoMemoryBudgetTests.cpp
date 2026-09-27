#include "render/shared/VideoMemoryBudget.h"

#include <cstdio>
#include <stdexcept>

namespace
{
using namespace Priston::Render;
constexpr std::uint64_t kMiB = 1024ull * 1024ull;
// 1920x1080 RGBA16F color and D24S8 depth: about 24 MiB per sample.
constexpr std::uint64_t kBytesPerSample = 1920ull * 1080ull * 12ull;

void Require(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}

VideoMemoryStatus Headroom(std::int64_t mebibytes, std::uint64_t evictions = 0)
{
    VideoMemoryStatus status;
    status.valid = true;
    status.headroom = mebibytes * static_cast<std::int64_t>(kMiB);
    status.evictions = evictions;
    return status;
}

void TestInitialCap()
{
    SceneSampleGovernor roomy;
    Require(roomy.Update(Headroom(2048), kBytesPerSample, 8, 0.0) == 8, "Ample memory did not allow the limit");
    SceneSampleGovernor tight;
    Require(tight.Update(Headroom(180), kBytesPerSample, 8, 0.0) == 4, "The first scene allocation ignored the budget");
    SceneSampleGovernor none;
    Require(none.Update(Headroom(10), kBytesPerSample, 8, 0.0) == 1, "An exhausted budget kept multisampling");
    SceneSampleGovernor unknown;
    Require(unknown.Update(VideoMemoryStatus{}, kBytesPerSample, 8, 0.0) == 8,
        "An unknown budget changed the configured limit");
}

void TestStepDownAndRecovery()
{
    SceneSampleGovernor governor;
    Require(governor.Update(Headroom(2048), kBytesPerSample, 8, 0.0) == 8, "Initial cap");
    Require(governor.Update(Headroom(-50), kBytesPerSample, 8, 0.5) == 8, "Stepped down within a second");
    Require(governor.Update(Headroom(-50), kBytesPerSample, 8, 1.0) == 4, "Over budget did not halve the cap");
    Require(governor.Update(Headroom(-10), kBytesPerSample, 8, 1.5) == 4, "Stepped down twice within a second");
    Require(governor.Update(Headroom(-10), kBytesPerSample, 8, 2.0) == 2, "Persisting pressure did not halve again");
    // Recovery needs room for the next count and a reserve, held for ten seconds.
    Require(governor.Update(Headroom(80), kBytesPerSample, 8, 3.0) == 2, "Stepped up without a reserve");
    for (double seconds = 4.0; seconds < 13.0; seconds += 0.5)
        Require(governor.Update(Headroom(200), kBytesPerSample, 8, seconds) == 2, "Stepped up before ten seconds");
    Require(governor.Update(Headroom(200), kBytesPerSample, 8, 14.0) == 4, "Recovered memory did not restore the cap");
    Require(governor.Update(Headroom(200), kBytesPerSample, 8, 20.0) == 4, "Stepped up again before ten seconds");
    Require(governor.Update(Headroom(40), kBytesPerSample, 8, 21.0) == 4, "A small headroom was treated as pressure");
    Require(governor.Update(Headroom(300), kBytesPerSample, 8, 32.0) == 4, "A broken comfortable period was not restarted");
    Require(governor.Update(Headroom(300), kBytesPerSample, 8, 42.0) == 8, "The limit was not reached again");
    Require(governor.Update(Headroom(300), kBytesPerSample, 4, 43.0) == 4, "A lowered limit was not applied at once");
}

void TestEvictions()
{
    SceneSampleGovernor governor;
    Require(governor.Update(Headroom(2048, 7), kBytesPerSample, 8, 0.0) == 8, "Earlier evictions lowered the cap");
    Require(governor.Update(Headroom(2048, 7), kBytesPerSample, 8, 2.0) == 8, "Unchanged evictions lowered the cap");
    Require(governor.Update(Headroom(2048, 9), kBytesPerSample, 8, 3.0) == 4, "A new eviction did not lower the cap");
}
} // namespace

int main()
{
    try
    {
        TestInitialCap();
        TestStepDownAndRecovery();
        TestEvictions();
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
