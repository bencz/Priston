#pragma once

#include <algorithm>

namespace Priston::Presentation
{
// DarkLevel is the interpolated environment darkness, not the binary game-hour
// switch. Keep lamps and their additive lens sprites on the same smooth curve.
inline float NightLampIntensity(int darkness)
{
    const float t = std::clamp((static_cast<float>(darkness) - 24.0f) / 120.0f, 0.0f, 1.0f);
    return 0.9f * t * t * (3.0f - 2.0f * t);
}

inline int NightLampChannel(int channel, int darkness)
{
    return static_cast<int>(channel * NightLampIntensity(darkness));
}
}
