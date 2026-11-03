#include "game/world/WeatherSchedule.h"

#include <algorithm>
#include <cmath>

namespace Priston::Game::World
{
namespace
{
// SplitMix64's finaliser: one well-spread draw per cycle number.
std::uint64_t Mix(std::uint64_t value)
{
    value += 0x9E3779B97F4A7C15ull;
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ull;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBull;
    return value ^ (value >> 31);
}

float Smooth(float t)
{
    return t * t * (3.0f - 2.0f * t);
}

float Spell(std::uint64_t draw, std::uint64_t spell)
{
    return static_cast<float>(Mix(draw ^ spell) & 0xFFFF) / 65535.0f;
}

float Lerp(float from, float to, float t)
{
    return from + (to - from) * t;
}

// The rain's density as it falls: it starts at a third of the cycle's rain and swells to it over kRainSwellMinutes,
// eases off over the last kRainSwellMinutes, and between them comes and goes in spells of kSpellMinutes (from 60% to
// all of it, eased from one spell's draw to the next).
std::uint8_t Varied(std::uint8_t peak, std::uint64_t minutes, std::int64_t sinceRain, std::uint64_t draw)
{
    constexpr std::int64_t kRainMinutes = kCloudyMinutes - 2 * kRampMinutes;
    const float swell = std::min(1.0f,
        static_cast<float>(std::min(sinceRain, kRainMinutes - sinceRain)) / static_cast<float>(kRainSwellMinutes));
    const std::uint64_t spell = minutes / kSpellMinutes;
    const float along = Smooth(static_cast<float>(minutes % kSpellMinutes) / static_cast<float>(kSpellMinutes));
    const float spells = Lerp(Spell(draw, spell), Spell(draw, spell + 1), along);
    const float density = static_cast<float>(peak) * Lerp(1.0f / 3.0f, 1.0f, swell) * Lerp(0.6f, 1.0f, spells);
    const float stepped = std::round(density / kDensityStep) * kDensityStep;
    return static_cast<std::uint8_t>(std::clamp(stepped, static_cast<float>(kDensityStep), static_cast<float>(peak)));
}
} // namespace

WeatherState WeatherAt(std::uint32_t worldMinutes)
{
    const std::uint64_t minutes = worldMinutes;
    const std::uint64_t minute = minutes % kWeatherCycleMinutes;
    if(minute <= kCloudsMinute || minute >= kCloudsMinute + kCloudyMinutes)
        return {};
    const std::uint64_t draw = Mix(minutes / kWeatherCycleMinutes);
    const auto heading = static_cast<std::uint8_t>(draw >> 8);
    const std::uint64_t gust = draw >> 16;
    // Three cycles in ten rain lightly, a third steadily, a fifth heavily and the rest storm.
    const std::uint64_t roll = draw % 100;
    WeatherKind kind = WeatherKind::Rain;
    std::uint8_t peak = kLightRain;
    int wind = 16 + static_cast<int>(gust % 64);
    if(roll >= 85)
    {
        kind = WeatherKind::Storm;
        peak = kStormRain;
        wind = 128 + static_cast<int>(gust % 128);
    }
    else if(roll >= 65)
    {
        peak = kHeavyRain;
        wind = 64 + static_cast<int>(gust % 96);
    }
    else if(roll >= 30)
    {
        peak = kSteadyRain;
        wind = 32 + static_cast<int>(gust % 80);
    }
    const bool raining = minute > kCloudsMinute + kRampMinutes && minute < kCloudsMinute + kCloudyMinutes - kRampMinutes;
    if(!raining)
        return {WeatherKind::Overcast, 0, heading, static_cast<std::uint8_t>(wind / 2)};
    const auto sinceRain = static_cast<std::int64_t>(minute - kCloudsMinute - kRampMinutes);
    return {kind, Varied(peak, minutes, sinceRain, draw), heading, static_cast<std::uint8_t>(wind)};
}
} // namespace Priston::Game::World
