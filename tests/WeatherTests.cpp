#include "game/world/WeatherSchedule.h"
#include "presentation/environment/WeatherPresentation.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace Priston::Game::World;
using Priston::Presentation::WeatherPresentation;

namespace
{
void Require(bool condition, const std::string &message)
{
    if(!condition)
        throw std::runtime_error(message);
}

// The schedule keeps the original's rain window and draws each cycle's kind, density and wind the same on every
// client: overcast at its ends, rain in its middle, the density within the cycle's rain, a third of it at the start.
void TestSchedule()
{
    int kinds[4] = {};
    for(std::uint32_t cycle = 0; cycle < 400; ++cycle)
    {
        const std::uint32_t start = cycle * kWeatherCycleMinutes;
        Require(WeatherAt(start + kCloudsMinute).kind == WeatherKind::Clear &&
            WeatherAt(start + kCloudsMinute + kCloudyMinutes).kind == WeatherKind::Clear,
            "the sky clouds over outside the original's window");
        const WeatherState gathering = WeatherAt(start + kCloudsMinute + 1);
        Require(gathering.kind == WeatherKind::Overcast && gathering.intensity == 0, "the clouds gather with rain");
        const WeatherState raining = WeatherAt(start + kCloudsMinute + kRampMinutes + 1);
        const WeatherState full = WeatherAt(start + kCloudsMinute + kCloudyMinutes / 2);
        Require(raining.Raining() && full.Raining() && raining.kind == full.kind && raining.windHeading == full.windHeading &&
            gathering.wind == full.wind / 2, "a cycle's rain changes kind or wind as it falls");
        // A rain starts at about a third of its peak and falls at 60% to all of it once swollen; only a storm passes
        // a heavy rain's peak.
        Require(raining.intensity <= kStormRain * 0.36f + kDensityStep && full.intensity >= raining.intensity &&
            full.intensity >= kLightRain * 0.6f - kDensityStep &&
            (full.kind == WeatherKind::Storm || full.intensity <= kHeavyRain), "the rain's density leaves its cycle's range");
        Require(WeatherAt(start + kCloudsMinute + kCloudyMinutes / 2).intensity == full.intensity,
            "the schedule is not the same on every reading");
        ++kinds[static_cast<int>(full.kind)];
    }
    std::printf("Weather: %d rains and %d storms in 400 cycles\n", kinds[2], kinds[3]);
    Require(kinds[3] > 30 && kinds[3] < 90 && kinds[2] + kinds[3] == 400, "storms are not about one cycle in seven");
}

// The presentation eases in at its own pace whatever the frame rate, snaps on entry, clears while the setting is off,
// and flashes and thunders only in a storm.
void TestPresentation()
{
    WeatherState rain{WeatherKind::Rain, 255, 64, 255};
    WeatherPresentation slow, fast;
    for(int i = 0; i < 60; ++i)
        slow.Update(rain, true, 1.0f / 30.0f);
    for(int i = 0; i < 288; ++i)
        fast.Update(rain, true, 1.0f / 144.0f);
    Require(std::fabs(slow.Cloud() - fast.Cloud()) < 1e-4f && std::fabs(slow.Rain() - 0.5f) < 1e-4f &&
        std::fabs(slow.Cloud() - 2.0f / WeatherPresentation::kCloudSeconds) < 1e-4f, "the weather eases by the frame rate");
    Require(slow.Wind()[0] > 0.8f * WeatherPresentation::kMaxWind && std::fabs(slow.Wind()[1]) < 1.0f,
        "the wind does not blow toward +x at heading 64");

    WeatherPresentation entry;
    entry.Snap(rain, true);
    Require(entry.Cloud() == 1.0f && entry.Rain() == 1.0f, "entering a rain showed a clear sky first");
    entry.Update(rain, false, WeatherPresentation::kRainSeconds);
    Require(entry.Rain() == 0.0f && entry.Cloud() < 1.0f, "the rain stayed with the weather off");

    WeatherPresentation storm, steady;
    const WeatherState stormy{WeatherKind::Storm, 255, 0, 200};
    float flash = 0.0f, steadyFlash = 0.0f;
    int thunders = 0;
    for(int i = 0; i < 70 * 120; ++i)
    {
        storm.Update(stormy, true, 1.0f / 70.0f);
        steady.Update(rain, true, 1.0f / 70.0f);
        flash = std::max(flash, storm.Flash());
        steadyFlash = std::max(steadyFlash, steady.Flash());
        thunders += static_cast<int>(storm.Thunders().size()) + static_cast<int>(steady.Thunders().size());
    }
    std::printf("Storm: brightest flash %.2f, %d thunders in two minutes\n", flash, thunders);
    Require(flash > 0.2f && thunders > 3 && steadyFlash == 0.0f, "only a storm flashes and thunders");
}
} // namespace

int RunWeatherTests()
{
    TestSchedule();
    TestPresentation();
    std::printf("Weather tests passed\n");
    return 0;
}
