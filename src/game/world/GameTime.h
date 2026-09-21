#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// Shared server/gameplay schedule. Presentation must consume this schedule;
// it must not invent another day length, sunrise, or sunset clock.
#define GAME_WORLDTIME_MIN 800
#define GAME_HOUR_DAY 4
#define GAME_HOUR_GLOW 22
#define GAME_HOUR_DARKNESS 23
#define GAME_HOUR_NIGHT 24

namespace Priston::Game::World
{
inline constexpr int kMinutesPerDay = 24 * 60;
inline constexpr int kDawnMinute = GAME_HOUR_DAY * 60;
inline constexpr int kGlowMinute = GAME_HOUR_GLOW * 60;
inline constexpr int kDarknessMinute = GAME_HOUR_DARKNESS * 60;

inline std::uint32_t TimeOfDayMinutes(std::uint32_t serverWorldMinute, std::int32_t debugOffset = 0)
{
    auto minute = (static_cast<std::int64_t>(serverWorldMinute) + debugOffset) % kMinutesPerDay;
    if(minute < 0) minute += kMinutesPerDay;
    return static_cast<std::uint32_t>(minute);
}

// Only interpolate the current synchronized minute. A delayed minute update
// cannot make the renderer run ahead into another hour on its own.
inline float InterpolateTimeOfDay(std::uint32_t worldMinute, std::int32_t debugOffset,
    std::uint32_t elapsedMilliseconds)
{
    return static_cast<float>(TimeOfDayMinutes(worldMinute, debugOffset)) +
        std::min(static_cast<float>(elapsedMilliseconds) / GAME_WORLDTIME_MIN, 0.999f);
}

inline float WrapTimeOfDay(float minutes)
{
    if(!std::isfinite(minutes)) return 0.0f;
    const float wrapped = std::fmod(minutes, static_cast<float>(kMinutesPerDay));
    return wrapped < 0 ? wrapped + kMinutesPerDay : wrapped;
}

// Indices into sFIELD::BackImageCode: day, glow, night. The server declares
// night at GAME_HOUR_DARKNESS, not at the 24:00 modulo boundary.
inline int SkyPeriod(float minutes)
{
    const float minute = WrapTimeOfDay(minutes);
    if(minute < kDawnMinute || minute >= kDarknessMinute) return 2;
    return minute < kGlowMinute ? 0 : 1;
}
}
