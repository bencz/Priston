#pragma once

#include <cstdint>

namespace Priston::Game::World
{
// The original's rain on the world clock (playmain.cpp, WeatherMode): in every cycle of kWeatherCycleMinutes game
// minutes the sky clouds over after minute kCloudsMinute, rains from kRampMinutes later until kRampMinutes before the
// end of the kCloudyMinutes spell, then clears; never in a dungeon, a room, an ice field or the SoD. The original's rain
// was always the same; here each cycle's number draws its rain (light, steady or heavy, or a storm) and its wind, and
// the rain swells, comes and goes and eases off as it falls, so every client agrees on it (after Etervale's
// WeatherSchedule).
inline constexpr std::uint32_t kWeatherCycleMinutes = 8192;
inline constexpr std::uint32_t kCloudsMinute = 512;
inline constexpr std::uint32_t kCloudyMinutes = 420;
inline constexpr std::uint32_t kRampMinutes = 60;
// The rain swells and eases over kRainSwellMinutes, comes and goes in spells of kSpellMinutes, and its density changes
// in steps of kDensityStep (about once a spell).
inline constexpr std::uint32_t kRainSwellMinutes = 30;
inline constexpr std::uint32_t kSpellMinutes = 15;
inline constexpr int kDensityStep = 8;
// A cycle's rain at its fullest: light, steady or heavy; a storm rains at the most. A rain no denser than
// kLightRainMost is light.
inline constexpr std::uint8_t kLightRain = 96;
inline constexpr std::uint8_t kSteadyRain = 160;
inline constexpr std::uint8_t kHeavyRain = 224;
inline constexpr std::uint8_t kStormRain = 255;
inline constexpr std::uint8_t kLightRainMost = (kLightRain + kSteadyRain) / 2;

enum class WeatherKind : std::uint8_t
{
    Clear,
    Overcast,
    Rain,
    Storm
};

// intensity: the rain's density, 1..255 while it rains and 0 otherwise. The wind blows toward windHeading (256 steps
// of the compass, 0 toward +z, 64 toward +x) with the strength wind (0..255).
struct WeatherState
{
    WeatherKind kind = WeatherKind::Clear;
    std::uint8_t intensity = 0;
    std::uint8_t windHeading = 0;
    std::uint8_t wind = 0;

    bool Raining() const { return kind == WeatherKind::Rain || kind == WeatherKind::Storm; }
};

// The weather at a world clock reading (game minutes, dwGameWorldTime).
WeatherState WeatherAt(std::uint32_t worldMinutes);
} // namespace Priston::Game::World
