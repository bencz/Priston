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
    using namespace Priston::Presentation::Photometry;
    const auto dawn = ResolveEnvironmentLighting(300, 0, 0);
    const auto noon = ResolveEnvironmentLighting(720, 0, 0);
    const auto dusk = ResolveEnvironmentLighting(Priston::Game::World::kGlowMinute, 0, 0);
    const auto night = ResolveEnvironmentLighting(0, 0, 0);
    Require(dawn.enabled && dawn.sunlight[0] > dawn.sunlight[1] && dawn.sunlight[1] > dawn.sunlight[2],
        "dawn is not warm yellow");
    Require(dusk.sunlight[1] / dusk.sunlight[0] < dawn.sunlight[1] / dawn.sunlight[0],
        "sunset is not more orange than dawn");
    Require(noon.sunlight[2] / noon.sunlight[0] > 0.85f, "noon retained a twilight tint");
    Require(night.sunlight[0] > 0.0f && night.ambient[2] / night.ambient[0] > night.sunlight[2] / night.sunlight[0],
        "a clear night lacks moonlight under a bluer sky");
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
    // a high sun, the direct sun fading as its disc sets, the sky's twilight
    // below the horizon and a red low sun.
    Require(std::fabs(AirMass(1.5707963f) - 1.0f) < 0.01f && AirMass(0.0f) > 30.0f,
        "air mass does not follow the elevation");
    const auto high = ResolvePhotometricDaylight(720, 1.2f, std::sin(1.2f), 0.0f, 0.0f);
    Require(high.horizontalIlluminance > 90000.0f && high.horizontalIlluminance < 130000.0f &&
        Luminance(high.directIlluminance) * std::sin(1.2f) > 0.7f * high.horizontalIlluminance && !high.moon,
        "a high sun is not a sunny day");
    Require(SunIlluminance(-0.01f) == 0.0f && SunIlluminance(0.0f) > 0.0f &&
        SkyIlluminance(-0.1f) < SkyIlluminance(0.0f) && SkyIlluminance(-0.1f) > 0.0f,
        "the sun or the sky does not set smoothly");
    const auto low = ResolvePhotometricDaylight(720, 0.1f, 0.42f, 0.0f, 0.0f);
    Require(low.directIlluminance[0] > 1.5f * low.directIlluminance[2], "a low sun is not orange");
    const auto overcast = ResolvePhotometricDaylight(720, 1.2f, std::sin(1.2f), 1.0f, 0.0f);
    Require(overcast.horizontalIlluminance < 0.6f * high.horizontalIlluminance &&
        Luminance(overcast.directIlluminance) < 0.3f * Luminance(high.directIlluminance),
        "an overcast sky keeps the clear day's light");
    // Exposure: a white horizontal surface shows the compensation of the
    // metered light, half a stop above one by day and dimmed at night.
    const auto Level = [](const EnvironmentLightingFrame& frame)
    {
        return Luminance(frame.ambient) + Luminance(frame.sunlight) * frame.toSun[1];
    };
    const auto Lux = [&](const EnvironmentLightingFrame& frame) { return Level(frame) * kPi / frame.exposure; };
    Require(std::fabs(Level(noon) - std::exp2(kDayKeyStops)) < 1e-3f && noon.ev100 > 15.0f,
        "a sunny day does not show its key");
    Require(night.ev100 < 4.0f && Level(night) < 0.5f && Level(night) > 0.25f, "the night is not dimmed");
    Require(Luminance(noon.sunlight) * noon.toSun[1] > 0.7f * Level(noon) && Luminance(noon.ambient) < 0.3f * Level(noon),
        "noon shadows lack daylight contrast");
    Require(noon.ambient[2] / noon.ambient[0] > noon.sunlight[2] / noon.sunlight[0], "the sky is not bluer than the sun");
    Require(noon.groundAlbedo == kGroundAlbedo && night.groundAlbedo == kGroundAlbedo, "the ground does not reflect light");
    // Lamps: a stage lamp's level gives 2 * 10 lux at its reference distance;
    // effect lights keep a share of the daylight, at least a lamp level's.
    Require(std::fabs(noon.lampRadiance - kNightReferenceIlluminance * kLampLevelScale * noon.exposure / kPi) <
        1e-6f * noon.lampRadiance && std::fabs(noon.effectRadiance / noon.exposure * kPi -
        kEffectDaylightShare * Lux(noon)) < 1e-3f * kEffectDaylightShare * Lux(noon) &&
        std::fabs(night.effectRadiance / night.exposure * kPi - kNightReferenceIlluminance) < 1e-4f,
        "lamps or effect lights do not follow the photometric scale");
    Require(ResolveEnvironmentLighting(240, 0, 0).sunlight[0] < 0.01f * Luminance(noon.sunlight) &&
        DirectionalShadowOpacity(dawn) == 1.0f, "dawn left a bright sky without direct sun/shadows for a game hour");
    Require(Lux(ResolveEnvironmentLighting(1320, 0, 0)) > 1000.0f && Lux(ResolveEnvironmentLighting(1380, 0, 0)) < 1500.0f,
        "sunset ended before the game entered its glow period");
    const auto east = ResolveEnvironmentLighting(240, 0, 0);
    const auto lateDay = ResolveEnvironmentLighting(1200, 0, 0);
    const auto west = ResolveEnvironmentLighting(1380, 0, 0);
    Require(east.toSun[0] > 0 && std::fabs(noon.toSun[0]) < 1e-6f &&
        west.toSun[0] < 0 && lateDay.toSun[0] > west.toSun[0],
        "solar arc does not cover the server's entire day");
    // The late day never brightens again: neither the metered light nor the
    // displayed level of the ground, until the moon rises after 23:00.
    for(float weather : {0.0f, 0.5f, 1.0f})
    {
        auto last = ResolveEnvironmentLighting(1020, weather, weather);
        for(int step = 1; step <= 7200; ++step)
        {
            const auto next = ResolveEnvironmentLighting(1020 + step * 0.05f, weather, weather);
            Require(Lux(next) <= Lux(last) * (1.0f + 1e-5f) && Level(next) <= Level(last) + 1e-5f,
                "twilight became brighter again before night");
            last = next;
        }
    }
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
    const auto cloud = ResolveEnvironmentLighting(720, 1, 0);
    const auto rain = ResolveEnvironmentLighting(720, 1, 1);
    const auto Direct = [](const EnvironmentLightingFrame& frame) { return Luminance(frame.sunlight) / frame.exposure; };
    const auto Sky = [](const EnvironmentLightingFrame& frame) { return Luminance(frame.ambient) / frame.exposure; };
    Require(Direct(rain) < Direct(cloud) && Direct(cloud) < 0.5f * Direct(noon) && Sky(cloud) > Sky(noon),
        "clouds do not turn direct sun into diffuse sky");
    Require(Lux(rain) < Lux(cloud) && Lux(cloud) < Lux(noon), "weather did not dim daylight");
    auto previous = ResolveEnvironmentLighting(-0.05f, 0, 0);
    float largestStep = 0;
    for(int step = 0; step <= 28800; ++step)
    {
        const auto current = ResolveEnvironmentLighting(step * 0.05f, 0, 0);
        const auto wrapped = ResolveEnvironmentLighting(step * 0.05f + 1440, 0, 0);
        float directionLength = 0;
        for(int axis = 0; axis < 3; ++axis)
        {
            directionLength += current.toSun[axis] * current.toSun[axis];
            Require(std::fabs(current.toSun[axis] - previous.toSun[axis]) < 0.001f,
                "sun/moon direction jumps at handoff or midnight");
        }
        Require(std::fabs(directionLength - 1.0f) < 1e-5f && current.toSun[1] >= 0.4199f,
            "sun/moon direction lost normalization or minimum elevation");
        // The displayed level of the ground moves by less than 3% of the day's
        // key per 0.05 minute, however fast the light falls at dusk.
        largestStep = std::max(largestStep, std::fabs(Level(current) - Level(previous)));
        Require(std::fabs(Level(current) - Level(previous)) < 0.03f * std::exp2(kDayKeyStops),
            "lighting jumps at a time key or midnight");
        // The wrapped minute keeps fewer fractional bits.
        for(int channel = 0; channel < 3; ++channel)
            Require(std::fabs(current.ambient[channel] - wrapped.ambient[channel]) < 1e-3f * current.ambient[channel] + 1e-5f &&
                std::fabs(current.sunlight[channel] - wrapped.sunlight[channel]) < 1e-3f * current.sunlight[channel] + 1e-5f &&
                current.ambient[channel] >= 0 && current.sunlight[channel] >= 0, "time curve is not cyclic");
        Require(Level(current) <= std::exp2(kDayKeyStops) * 1.0001f, "the ground shows more than the day's key");
        previous = current;
    }
    std::printf("Full day/night cycle: largest level step %.6f per 0.05 minute\n", largestStep);
    Require(!ResolveEnvironmentLighting(std::numeric_limits<float>::quiet_NaN(), 0, 0).enabled,
        "nonfinite clock accepted");
    // A break in the rain clouds lets kSunBreakLight of the sun through; a lightning flash adds cold sky light the
    // exposure does not follow.
    const auto clearSun = ResolvePhotometricDaylight(720, 1.2f, std::sin(1.2f), 0.0f, 0.0f);
    const auto shut = ResolvePhotometricDaylight(720, 1.2f, std::sin(1.2f), 1.0f, 0.3f);
    const auto broken = ResolvePhotometricDaylight(720, 1.2f, std::sin(1.2f), 1.0f, 0.3f, 1.0f);
    const auto flashed = ResolveEnvironmentLighting(720, 1, 1, 0.0f, 1.0f);
    const auto storm = ResolveEnvironmentLighting(720, 1, 1);
    Require(Luminance(broken.directIlluminance) > 0.69f * Luminance(clearSun.directIlluminance) &&
        Luminance(shut.directIlluminance) < 0.2f * Luminance(clearSun.directIlluminance),
        "a break in the clouds does not pass the sun");
    Require(Luminance(flashed.ambient) > 1.5f * Luminance(storm.ambient) && flashed.exposure == storm.exposure &&
        flashed.ambient[2] > flashed.ambient[0], "a lightning flash does not light the scene cold");

    StageShaderConstants constants{}, batch{};
    auto tinted = noon;
    tinted.colorBase[0] = -145.0f;
    PopulateEnvironmentLighting(tinted, constants);
    Require(constants.environmentAmbient[3] == 1 && constants.environmentSunlight[0] == noon.sunlight[0] &&
        constants.photometricLight[0] == noon.lampRadiance && constants.photometricLight[1] == noon.effectRadiance &&
        constants.environmentColorBase[0] == -145.0f, "environment capture lost payload");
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
    PopulateEnvironmentLighting(tinted, constants, false);
    Require(constants.environmentAmbient[3] == 0 && constants.photometricLight[0] == 0 &&
        constants.environmentColorBase[0] == 0, "backdrop received outdoor lighting");
    PopulateEnvironmentLighting({}, constants);
    Require(constants.environmentAmbient[3] == 0 && constants.photometricLight[1] == 0,
        "default/indoor frame enabled outdoor lighting");
}
}
int main()
{
    try { Run(); std::puts("environment lighting contracts passed"); return 0; }
    catch(const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); return 1; }
}
