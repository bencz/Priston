#include "render/scene/FrameUploadBudget.h"

#include <cstdio>
#include <stdexcept>

namespace
{
void Require(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}
} // namespace

// A frame's upload time follows its interval: the former fixed 2 ms at 60 FPS, less at higher rates, bounded both
// ways; the averaged interval moves an eighth of the way to each new interval and ignores a load's long pause.
int main()
{
    using std::chrono::microseconds;
    try
    {
        using Priston::Render::FrameUploadBudget;
        using Priston::Render::SmoothFrameInterval;
        Require(FrameUploadBudget(microseconds(16667)) == microseconds(2000), "60 FPS does not get 2 ms");
        Require(FrameUploadBudget(microseconds(6944)) == microseconds(833), "144 FPS does not get 0.83 ms");
        Require(FrameUploadBudget(microseconds(1000)) == microseconds(500), "a very fast frame goes below 0.5 ms");
        Require(FrameUploadBudget(microseconds(100000)) == microseconds(4000), "a slow frame goes above 4 ms");
        Require(SmoothFrameInterval(microseconds(16000), microseconds(8000)) == microseconds(15000),
            "the average does not move an eighth of the way");
        Require(SmoothFrameInterval(microseconds(16000), microseconds(5000000)) == microseconds(26500),
            "a long pause counts beyond 100 ms");
        microseconds average(16667);
        for (int frame = 0; frame < 64; ++frame)
            average = SmoothFrameInterval(average, microseconds(6944));
        Require(FrameUploadBudget(average) == microseconds(833), "a steady 144 FPS does not settle at 0.83 ms");
        std::puts("Frame upload budgets follow the frame interval.");
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
