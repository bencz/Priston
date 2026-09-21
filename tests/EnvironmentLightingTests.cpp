#include "presentation/environment/EnvironmentLighting.h"
#include "presentation/environment/SkyLighting.h"
#include "render/shared/EnvironmentLighting.h"
#include "render/passes/ShadowMaterialPolicy.h"
#include <cstdio>
#include <limits>
#include <stdexcept>

namespace
{
void Require(bool value, const char* message) { if(!value) throw std::runtime_error(message); }
void Run()
{
    using namespace Priston::Presentation;
    using namespace Priston::Render;
    using namespace Priston::Game::World;
    // Colors follow the supplied palette; phase times and peak direct strength
    // stay on the existing server schedule. No nighttime directional source.
    struct PaletteCase { float minute; float ambient[3]; float sun[3]; float strength; };
    const PaletteCase palette[] = {
        {0, {0.10f, 0.12f, 0.20f}, {0.10f, 0.12f, 0.22f}, 0},
        {kDawnMinute, {0.12f, 0.13f, 0.22f}, {0.12f, 0.13f, 0.24f}, 0},
        {kDawnMinute + 10, {0.40f, 0.35f, 0.34f}, {1.20f, 0.82f, 0.52f}, 0.34f},
        {300, {0.40f, 0.35f, 0.34f}, {1.20f, 0.82f, 0.52f}, 0.34f},
        {420, {0.58f, 0.57f, 0.58f}, {1.10f, 1.00f, 0.82f}, 0.36f},
        {720, {0.64f, 0.65f, 0.68f}, {1.00f, 0.97f, 0.86f}, 0.34f},
        {1020, {0.58f, 0.56f, 0.56f}, {1.12f, 0.99f, 0.80f}, 0.34f},
        {kGlowMinute, {0.40f, 0.33f, 0.32f}, {1.25f, 0.72f, 0.42f}, 0.32f},
        {kDarknessMinute, {0.16f, 0.16f, 0.24f}, {0.22f, 0.18f, 0.26f}, 0},
        {1440, {0.10f, 0.12f, 0.20f}, {0.10f, 0.12f, 0.22f}, 0}
    };
    for(const auto& expected : palette)
    {
        const auto actual = ResolveEnvironmentLighting(expected.minute, 0, 0, 0);
        const float peak = std::max({expected.sun[0], expected.sun[1], expected.sun[2]});
        const auto before = ResolveEnvironmentLighting(expected.minute - 0.001f, 0, 0, 0);
        const auto after = ResolveEnvironmentLighting(expected.minute + 0.001f, 0, 0, 0);
        for(int c = 0; c < 3; ++c)
        {
            Require(std::fabs(actual.ambient[c] - expected.ambient[c]) < 1e-6f &&
                std::fabs(actual.sunlight[c] - expected.sun[c] / peak * expected.strength) < 1e-6f,
                "palette color or scheduled sun strength changed");
            Require(std::fabs(after.ambient[c] - before.ambient[c]) < 1e-5f &&
                std::fabs(after.sunlight[c] - before.sunlight[c]) < 1e-5f,
                "palette is discontinuous at a scheduled key");
        }
    }
    const auto dawn = ResolveEnvironmentLighting(300, 0, 0, 0);
    const auto noon = ResolveEnvironmentLighting(720, 0, 0, 0);
    const auto dusk = ResolveEnvironmentLighting(Priston::Game::World::kGlowMinute, 0, 0, 0);
    const auto night = ResolveEnvironmentLighting(0, 0, 0, 160);
    Require(dawn.enabled && dawn.sunlight[0] > dawn.sunlight[1] && dawn.sunlight[1] > dawn.sunlight[2],
        "dawn is not warm yellow");
    Require(dusk.sunlight[1] / dusk.sunlight[0] < dawn.sunlight[1] / dawn.sunlight[0],
        "sunset is not more orange than dawn");
    Require(noon.sunlight[2] / noon.sunlight[0] > 0.85f, "noon retained a twilight tint");
    Require(night.sunlight[0] == 0 && night.ambient[2] > night.ambient[0], "night retained sunlight");
    // Server/gameplay time is an input, never a presentation accumulator.
    Require(GAME_WORLDTIME_MIN == 800 && kDawnMinute == 240 && kGlowMinute == 1320 &&
        kDarknessMinute == 1380, "server schedule changed");
    Require(TimeOfDayMinutes(1440 + 240) == 240 && TimeOfDayMinutes(0, -1) == 1439,
        "server minute/debug offset wrapping failed");
    Require(InterpolateTimeOfDay(1320, 0, 400) == 1320.5f &&
        InterpolateTimeOfDay(1320, 0, 60000) < 1321,
        "presentation advanced past the current server-synchronized minute");
    Require(InterpolateTimeOfDay(1439, 0, 10000) < 1440 &&
        InterpolateTimeOfDay(1440, 0, 0) == 0,
        "interpolation crossed midnight before the world clock");
    Require(SkyPeriod(239.99f) == 2 && SkyPeriod(240) == 0 && SkyPeriod(1319.99f) == 0 &&
        SkyPeriod(1320) == 1 && SkyPeriod(1379.99f) == 1 && SkyPeriod(1380) == 2,
        "sky differs from server day/glow/night boundaries");
    Require(ResolveEnvironmentLighting(240, 0, 0, 0).sunlight[0] == 0 &&
        ResolveEnvironmentLighting(242, 0, 0, 120).sunlight[0] > 0.001f &&
        ResolveEnvironmentLighting(250, 0, 0, 0).sunlight[0] == dawn.sunlight[0],
        "dawn left a bright sky without direct sun/shadows for a game hour");
    Require(ResolveEnvironmentLighting(1320, 0, 0, 0).sunlight[0] > 0.3f &&
        ResolveEnvironmentLighting(1380, 0, 0, 0).sunlight[0] == 0,
        "sunset ended before the game entered its glow period");
    const auto east = ResolveEnvironmentLighting(240, 0, 0, 0);
    const auto lateDay = ResolveEnvironmentLighting(1200, 0, 0, 0);
    const auto west = ResolveEnvironmentLighting(1380, 0, 0, 0);
    Require(east.toSun[0] > 0 && std::fabs(noon.toSun[0]) < 1e-6f &&
        west.toSun[0] < 0 && lateDay.toSun[0] > west.toSun[0],
        "solar arc does not cover the server's entire day");
    // Even with fixed darkness/weather/incidence, late-day ambient must not
    // brighten again. Increasing game darkness may only dim direct sun further.
    for(float weather : {0.0f, 0.5f, 1.0f})
    for(int darkness : {0, 24, 145})
    {
        auto last = ResolveEnvironmentLighting(1020, weather, weather, darkness);
        for(int step = 1; step <= 8400; ++step)
        {
            const auto next = ResolveEnvironmentLighting(1020 + step * 0.05f, weather, weather, darkness);
            for(int c = 0; c < 3; ++c)
                Require(next.ambient[c] <= last.ambient[c] + 1e-6f &&
                    next.sunlight[c] <= last.sunlight[c] + 1e-6f,
                    "twilight became brighter again before night");
            last = next;
        }
    }
    // Authored Ricarten sky endpoints, including the warm additive red that
    // used to start several seconds after its independent darkness fade.
    SkyLightingBlend authoredSky;
    const SkyLightSample dayBase{1, {0, 0, -10}}, glowBase{24, {28, 0, -30}}, nightBase{145, {-50, 0, 10}};
    authoredSky.Sample(dayBase, 0, 1300);
    auto previousBase = authoredSky.Sample(glowBase, 1, 1320);
    for(int step = 0; step <= 600; ++step)
    {
        const auto base = authoredSky.Sample(glowBase, 1, 1320 + step / 60.0f);
        for(int c = 0; c < 3; ++c)
            Require(base.color[c] - base.darkness <= previousBase.color[c] - previousBase.darkness + 1e-5f,
                "delayed authored sky tint brightened twilight");
        previousBase = base;
    }
    Require(authoredSky.Target().darkness == 29, "authored warm glow compensation changed");
    const auto fixedSample = authoredSky.Sample(nightBase, 2, 1380);
    for(int frame = 0; frame < 300; ++frame)
        Require(authoredSky.Sample(nightBase, 2, 1380).darkness == fixedSample.darkness,
            "sky lighting advanced without a synchronized clock change");
    Require(authoredSky.Sample(nightBase, 2, 1390).darkness == 145 &&
        authoredSky.Sample(nightBase, 2, 10).darkness == 145, "night transition failed across midnight");
    authoredSky.Sample(dayBase, 0, 240);
    Require(authoredSky.Sample(dayBase, 0, 250).darkness == 1 &&
        authoredSky.Sample(dayBase, 0, 1310).darkness == 1,
        "dawn blend lagged or restarted during a long server day");
    const auto cloud = ResolveEnvironmentLighting(720, 1, 0, 0);
    const auto rain = ResolveEnvironmentLighting(720, 1, 1, 0);
    Require(std::fabs(cloud.sunlight[0] / noon.sunlight[0] - 0.25f) < 1e-6f &&
        std::fabs(rain.sunlight[0] / noon.sunlight[0] - 0.08f) < 1e-6f,
        "cloud/rain direct-light transmission changed");
    Require(rain.ambient[0] < cloud.ambient[0] && cloud.ambient[0] < noon.ambient[0],
        "weather did not dim diffuse sky");
    auto previous = ResolveEnvironmentLighting(-0.05f, 0, 0, 0);
    for(int step = 0; step <= 28800; ++step)
    {
        const auto current = ResolveEnvironmentLighting(step * 0.05f, 0, 0, 0);
        const auto wrapped = ResolveEnvironmentLighting(step * 0.05f + 1440, 0, 0, 0);
        for(int channel = 0; channel < 3; ++channel)
        {
            // Largest ambient slope: dawn red changes 0.28 in ten minutes;
            // smoothstep's maximum derivative is 1.5, so a .05-minute step
            // changes at most .0021 (plus floating-point tolerance).
            Require(std::fabs(current.ambient[channel] - previous.ambient[channel]) < 0.0022f &&
                std::fabs(current.sunlight[channel] - previous.sunlight[channel]) < 0.003f,
                "lighting jumps at a time key or midnight");
            Require(std::fabs(current.ambient[channel] - wrapped.ambient[channel]) < 1e-5f &&
                std::fabs(current.sunlight[channel] - wrapped.sunlight[channel]) < 1e-5f,
                "time curve is not cyclic");
            Require(current.ambient[channel] >= 0 && current.sunlight[channel] >= 0 &&
                current.ambient[channel] + current.sunlight[channel] <= 1.1f, "unbounded light multiplier");
        }
        previous = current;
    }
    Require(!ResolveEnvironmentLighting(std::numeric_limits<float>::quiet_NaN(), 0, 0, 0).enabled,
        "nonfinite clock accepted");
    Require(ResolveEnvironmentLighting(720, 0, 0, 220).sunlight[0] == 0,
        "darkness override retained sunlight");
    EnvironmentWeatherBlend slow, fast;
    slow.Update(0, true, 0); fast.Update(0, true, 0);
    for(int i = 0; i < 60; ++i) slow.Update(2, true, 1.0f / 30.0f);
    for(int i = 0; i < 288; ++i) fast.Update(2, true, 1.0f / 144.0f);
    Require(std::fabs(slow.Cloud() - fast.Cloud()) < 1e-5f &&
        std::fabs(slow.Rain() - (1 - std::exp(-1.0f))) < 1e-5f, "weather transition depends on FPS");
    EnvironmentWeatherBlend login;
    login.Update(2, true, 0);
    Require(login.Cloud() == 1 && login.Rain() == 1, "rainy login flashes clear weather");
    login.Update(2, false, 2);
    Require(login.Cloud() < 0.4f, "disabled weather retained rain");
    const float before = login.Cloud();
    login.Update(2, true, -1);
    Require(login.Cloud() == before, "negative elapsed time changed weather");

    StageShaderConstants constants{}, batch{};
    PopulateEnvironmentLighting(noon, constants);
    Require(constants.environmentAmbient[3] == 1 && constants.environmentSunlight[0] == noon.sunlight[0],
        "environment capture lost payload");
    for(auto blend : {BlendMode::Shadow, BlendMode::InverseShadow, BlendMode::Additive, BlendMode::AdditiveColor})
    {
        ConfigureShadowReceiver(blend, constants, batch);
        Require(batch.environmentAmbient[3] == 0, "overlay inherited base environmental light");
        ConfigureShadowReceiver(BlendMode::Opaque, constants, batch);
        Require(batch.environmentAmbient[3] == 1, "overlay state leaked to next opaque batch");
    }
    PopulateEnvironmentLighting(noon, constants, false);
    Require(constants.environmentAmbient[3] == 0, "backdrop received outdoor lighting");
    PopulateEnvironmentLighting({}, constants);
    Require(constants.environmentAmbient[3] == 0, "default/indoor frame enabled outdoor lighting");
}
}
int main()
{
    try { Run(); std::puts("environment lighting contracts passed"); return 0; }
    catch(const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); return 1; }
}
