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
    const auto dawn = ResolveEnvironmentLighting(300, 0, 0, 0);
    const auto noon = ResolveEnvironmentLighting(720, 0, 0, 0);
    const auto dusk = ResolveEnvironmentLighting(Priston::Game::World::kGlowMinute, 0, 0, 0);
    const auto night = ResolveEnvironmentLighting(0, 0, 0, 160);
    Require(dawn.enabled && dawn.sunlight[0] > dawn.sunlight[1] && dawn.sunlight[1] > dawn.sunlight[2],
        "dawn is not warm yellow");
    Require(dusk.sunlight[1] / dusk.sunlight[0] < dawn.sunlight[1] / dawn.sunlight[0],
        "sunset is not more orange than dawn");
    Require(noon.sunlight[2] / noon.sunlight[0] > 0.85f, "noon retained a twilight tint");
    Require(night.sunlight[0] > 0.001f && night.sunlight[2] > night.sunlight[1] &&
        night.sunlight[1] > night.sunlight[0], "clear night lacks cool directional moonlight");
    // Server/gameplay time is an input, never a presentation accumulator.
    using namespace Priston::Game::World;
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
    // Clear-sky daylight: an air mass of one at the zenith, about 100 klx at
    // a high sun, nothing direct once the sun has set, and a red low sun.
    Require(std::fabs(SolarAirMass(1.5707963f) - 1.0f) < 0.01f && SolarAirMass(0.0f) > 30.0f,
        "air mass does not follow the elevation");
    const auto high = ResolveDaylight(1.2f, std::sin(1.2f), 1.0f, 0.0f);
    Require(high.horizontal > 90000.0f && high.horizontal < 130000.0f && high.directShare > 0.7f,
        "a high sun is not a sunny day");
    Require(ResolveDaylight(0.0f, 0.42f, 1.0f, 0.0f).directShare == 0.0f, "the set sun still lights directly");
    const auto low = ResolveDaylight(0.1f, 0.42f, 1.0f, 0.0f);
    Require(low.sunHue[0] > 1.2f && low.sunHue[2] < 0.6f && std::fabs(DaylightLuminance(low.sunHue) - 1.0f) < 1e-5f,
        "a low sun is not orange with unit luminance");
    const auto overcast = ResolveDaylight(1.2f, std::sin(1.2f), 0.25f, 1.0f);
    Require(overcast.horizontal < 0.6f * high.horizontal && overcast.directShare < 0.4f,
        "an overcast sky keeps the clear day's light");
    Require(std::fabs(SolarElevation(720) - std::asin(1.0f / std::sqrt(1.0f + 0.35f * 0.35f))) < 1e-5f &&
        SolarElevation(1300) < 0.2f && SolarElevation(1300) > 0.0f && SolarElevation(0) == 0.0f,
        "solar elevation ignores the arc below the shadow limit");
    // The sun rises from the horizon: direct light grows from zero at dawn
    // and casts full shadows within a game hour.
    Require(ResolveEnvironmentLighting(240, 0, 0, 0).sunlight[0] == 0 &&
        ResolveEnvironmentLighting(250, 0, 0, 0).sunlight[0] > 0.01f &&
        DirectionalShadowOpacity(dawn) == 1.0f, "dawn left a bright sky without direct sun/shadows for a game hour");
    // Daylight divides the classic level of a horizontal surface: at noon the
    // sun gives about three quarters of it, the sky the bluer rest. The sun's
    // part reaches surfaces dimmed by kDirectSunScale.
    const auto Level = [](const EnvironmentLightingFrame& frame)
    {
        return DaylightLuminance(frame.ambient) + DaylightLuminance(frame.sunlight) * frame.toSun[1];
    };
    const float noonSun = DaylightLuminance(noon.sunlight) * noon.toSun[1] / kDirectSunScale;
    const float noonClassic = DaylightLuminance(noon.ambient) + noonSun;
    Require(std::fabs(noonClassic - (DaylightLuminance(kEnvironmentLightKeys[5].ambient) +
        DaylightLuminance(kEnvironmentLightKeys[5].sunColor) * kEnvironmentLightKeys[5].sunStrength * noon.toSun[1])) < 1e-5f,
        "noon changed the classic brightness of the ground");
    Require(std::fabs(Level(noon) - (DaylightLuminance(noon.ambient) + kDirectSunScale * noonSun)) < 1e-5f &&
        kDirectSunScale < 1.0f, "the sun's part of noon light is not dimmed");
    Require(noonSun > 0.7f * noonClassic && DaylightLuminance(noon.ambient) < 0.3f * noonClassic,
        "noon shadows lack daylight contrast");
    Require(noon.ambient[2] / noon.ambient[0] > noon.sunlight[2] / noon.sunlight[0],
        "the sky is not bluer than the sun");
    Require(noon.groundAlbedo == kGroundAlbedo && ResolveEnvironmentLighting(0, 0, 0, 145).groundAlbedo == kGroundAlbedo,
        "the ground does not reflect light");
    Require(ResolveEnvironmentLighting(1320, 0, 0, 0).sunlight[0] > 0.3f &&
        ResolveEnvironmentLighting(1380, 0, 0, 0).sunlight[0] == 0,
        "sunset ended before the game entered its glow period");
    const auto east = ResolveEnvironmentLighting(240, 0, 0, 0);
    const auto lateDay = ResolveEnvironmentLighting(1200, 0, 0, 0);
    const auto west = ResolveEnvironmentLighting(1380, 0, 0, 0);
    Require(east.toSun[0] > 0 && std::fabs(noon.toSun[0]) < 1e-6f &&
        west.toSun[0] < 0 && lateDay.toSun[0] > west.toSun[0],
        "solar arc does not cover the server's entire day");
    // Even with fixed darkness/weather, the late day must not brighten again:
    // neither the classic level of the ground nor the sun's part of its light.
    // The sky's part grows as the sun sets; as it replaces the dimmed sun the
    // surface level may recover a fraction of a percent: at most a fifth of a
    // percent above the afternoon's (0.13% measured, about a third of an 8-bit
    // step), where the reddening sun tightens the channel ceiling on its share.
    const auto ClassicLevel = [&](const EnvironmentLightingFrame& frame, float minute)
    {
        const float sun = DaylightLuminance(frame.sunlight) * frame.toSun[1];
        return Level(frame) + (Priston::Game::World::SkyPeriod(minute) != 2 ? sun / kDirectSunScale - sun : 0.0f);
    };
    for(float weather : {0.0f, 0.5f, 1.0f})
    for(int darkness : {0, 24, 145})
    {
        auto last = ResolveEnvironmentLighting(1020, weather, weather, darkness);
        const float afternoon = Level(last);
        float lastMinute = 1020;
        for(int step = 1; step <= 7200; ++step)
        {
            const float minute = 1020 + step * 0.05f;
            const auto next = ResolveEnvironmentLighting(minute, weather, weather, darkness);
            Require(ClassicLevel(next, minute) <= ClassicLevel(last, lastMinute) + 1e-6f &&
                Level(next) <= afternoon * 1.002f &&
                DaylightLuminance(next.sunlight) * next.toSun[1] <= DaylightLuminance(last.sunlight) * last.toSun[1] + 1e-4f,
                "twilight became brighter again before night");
            last = next;
            lastMinute = minute;
        }
    }
    // Night introduces directionality by transferring ambient energy, not by
    // adding daylight to a bright baked map. Clouds/rain suppress that contrast.
    for(float minute : {1380.0f, 1385.0f, 1390.0f, 0.0f, 90.0f, 230.0f, 235.0f, 240.0f})
    {
        const auto moon = ResolveEnvironmentLighting(minute, 0, 0, 145);
        constexpr float budget[] = {0.64f, 0.68f, 0.76f};
        for(int c = 0; c < 3; ++c)
            Require(std::fabs(moon.ambient[c] + moon.sunlight[c] - budget[c]) < 1e-6f,
                "moonlight brightened the full-incidence night budget");
    }
    const auto clearMoon = ResolveEnvironmentLighting(0, 0, 0, 145);
    const auto rainMoon = ResolveEnvironmentLighting(0, 1, 1, 145);
    Require(std::fabs(rainMoon.sunlight[2] / clearMoon.sunlight[2] - 0.08f) < 1e-6f &&
        ResolveEnvironmentLighting(0, 0, 0, 220).sunlight[2] == 0,
        "rain/darkness override does not suppress moonlight");
    // Authored Ricarten sky endpoints, including the warm additive red that
    // used to start several seconds after its independent darkness fade.
    SkyLightingBlend authoredSky;
    const SkyLightSample dayBase{1, {0, 0, -10}}, glowBase{24, {28, 0, -30}}, nightBase{145, {-50, 0, 10}};
    const int fieldCodes[3]{2, 3, 1}; // Forest/Ricarten day, glow and night codes.
    Require(OutdoorLightingCode(0, true, fieldCodes, 720) == 2 &&
        OutdoorLightingCode(0, true, fieldCodes, 1320) == 3 &&
        OutdoorLightingCode(0, true, fieldCodes, 1380) == 1 &&
        OutdoorLightingCode(0, true, fieldCodes, 1439) == 1,
        "weather dome replaced the map's clock-dependent lighting profile");
    Require(OutdoorLightingCode(2, false, fieldCodes, 720) == 2 &&
        OutdoorLightingCode(128, false, fieldCodes, 720) == -1,
        "special sky override was captured as ordinary outdoor lighting");
    SkyLightingBlend rainyNight;
    rainyNight.Sample(nightBase, OutdoorLightingCode(1, false, fieldCodes, 1400), 1400);
    Require(rainyNight.Sample(nightBase, OutdoorLightingCode(0, true, fieldCodes, 1410), 1410).darkness == 145,
        "rain during the night reset darkness and extinguished night lamps");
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
    Require(rain.sunlight[0] < cloud.sunlight[0] && cloud.sunlight[0] < 0.5f * noon.sunlight[0] &&
        cloud.ambient[0] > noon.ambient[0], "clouds do not turn direct sun into diffuse sky");
    Require(Level(rain) < Level(cloud) && Level(cloud) < Level(noon), "weather did not dim daylight");
    auto previous = ResolveEnvironmentLighting(-0.05f, 0, 0, 0);
    float maximumAmbientStep = 0;
    for(int step = 0; step <= 28800; ++step)
    {
        const auto current = ResolveEnvironmentLighting(step * 0.05f, 0, 0, 0);
        const auto wrapped = ResolveEnvironmentLighting(step * 0.05f + 1440, 0, 0, 0);
        float directionLength = 0;
        for(int axis = 0; axis < 3; ++axis)
        {
            directionLength += current.toSun[axis] * current.toSun[axis];
            Require(std::fabs(current.toSun[axis] - previous.toSun[axis]) < 0.001f,
                "sun/moon direction jumps at handoff or midnight");
        }
        Require(std::fabs(directionLength - 1.0f) < 1e-5f && current.toSun[1] >= 0.4199f,
            "sun/moon direction lost normalization or minimum elevation");
        for(int channel = 0; channel < 3; ++channel)
        {
            maximumAmbientStep = std::max(maximumAmbientStep,
                std::fabs(current.ambient[channel] - previous.ambient[channel]));
            // Smoothstep's maximum derivative is 1.5. A 0.18 transfer over
            // ten minutes permits 0.00135 per 0.05-minute step, plus rounding.
            Require(std::fabs(current.ambient[channel] - previous.ambient[channel]) < 0.0015f &&
                std::fabs(current.sunlight[channel] - previous.sunlight[channel]) < 0.003f,
                "lighting jumps at a time key or midnight");
            Require(std::fabs(current.ambient[channel] - wrapped.ambient[channel]) < 1e-5f &&
                std::fabs(current.sunlight[channel] - wrapped.sunlight[channel]) < 1e-5f,
                "time curve is not cyclic");
            Require(current.ambient[channel] >= 0 && current.sunlight[channel] >= 0 &&
                current.ambient[channel] + current.sunlight[channel] <= kMaxEnvironmentLight + 1e-5f,
                "unbounded light multiplier");
        }
        previous = current;
    }
    std::printf("Full day/night cycle: maximum ambient step %.6f per 0.05 minute\n", maximumAmbientStep);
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
    // Rain/night tint and fog must not turn the white border of the actor blob
    // shadow into a dark square; authored (not self-illuminated) masks keep them.
    constants.colorAdjustment[0] = constants.colorAdjustment[1] = constants.colorAdjustment[2] = -64;
    constants.fogColor[0] = constants.fogColor[1] = constants.fogColor[2] = 0.4f;
    ConfigureShadowReceiver(BlendMode::Shadow, constants, batch, true);
    Require(batch.colorAdjustment[0] == 0 && batch.fogColor[0] == 1 && batch.fogColor[2] == 1,
        "blob shadow mask is tinted or fogged below neutral white");
    ConfigureShadowReceiver(BlendMode::InverseShadow, constants, batch, true);
    Require(batch.fogColor[1] == 0, "inverse shadow mask does not fog toward neutral black");
    ConfigureShadowReceiver(BlendMode::Shadow, constants, batch);
    Require(batch.colorAdjustment[0] == -64 && batch.fogColor[0] == 0.4f, "authored shadow mask lost its tint or fog");
    ConfigureShadowReceiver(BlendMode::Alpha, constants, batch, true);
    Require(batch.colorAdjustment[1] == -64 && batch.fogColor[1] == 0.4f, "self-illuminated alpha batch lost its tint");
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
