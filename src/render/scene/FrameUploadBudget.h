#pragma once

#include <algorithm>
#include <chrono>

namespace Priston::Render
{
// The time a frame spends uploading textures that workers prepared: 12% of the frame interval, at least 0.5 ms and at
// most 4 ms (2 ms at 60 FPS, 0.83 ms at 144).
inline std::chrono::microseconds FrameUploadBudget(std::chrono::microseconds frameInterval)
{
    using std::chrono::microseconds;
    return std::clamp(microseconds(frameInterval.count() * 12 / 100), microseconds(500), microseconds(4000));
}

// The frame interval the budget follows: a running average of the intervals between frames, each taken at most at
// 100 ms so a load's pause does not hold the budget at its maximum for long.
inline std::chrono::microseconds SmoothFrameInterval(std::chrono::microseconds average, std::chrono::microseconds interval)
{
    using std::chrono::microseconds;
    const auto bounded = std::clamp(interval, microseconds(1000), microseconds(100000));
    return microseconds((average.count() * 7 + bounded.count()) / 8);
}
} // namespace Priston::Render
