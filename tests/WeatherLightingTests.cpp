#include "core/AngleTables.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "game/world/field.h"
#include "presentation/environment/HoSky.h"
#include "core/CpuFeatures.h"
#include "LegacyModelFixtures.h"
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <chrono>
#include <filesystem>

namespace
{
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}
}

int RunWeatherLightingTests()
{
    // Runs in the test content copy (tests/assets_test/Client); HoSky loads and
    // upgrades its models there as it does game content.
    Priston::InitializeCpuFeatures();
    initSinCos();
    smConfig.ScreenColorBit = 32;
    auto actor = std::make_unique<smCHAR>();
    auto field = std::make_unique<sFIELD>();
    struct RestoreField
    {
        smCHAR* player = lpCurPlayer;
        sFIELD* field = StageField[0];
        ~RestoreField() { lpCurPlayer = player; StageField[0] = field; }
    } restore;
    actor->OnStageField = 0;
    lpCurPlayer = actor.get();
    StageField[0] = field.get();
    field->State = FIELD_STATE_FOREST;
    field->BackImageCode[0] = FIELD_BACKIMAGE_DAY;
    field->BackImageCode[1] = FIELD_BACKIMAGE_GLOWDAY;
    field->BackImageCode[2] = FIELD_BACKIMAGE_NIGHT;
    HoSky sky;
    sky.Create();
    // Exercise model preparation as well as climate lookup: a failed native
    // import must not silently turn a successful weather test into an empty sky.
    HoSkyDrawInfo dome;
    dome.SkyResInfoList.emplace_back();
    dome.SkyResInfoList.back().resName = "Effect\\Sky\\sky02\\day\\dayspace02.ase";
    dome.LoadRes(true);
    const auto &resource = dome.SkyResInfoList.front();
    Require(resource.stageSky && resource.pose && !resource.stageSky->Data().meshes.empty(),
        "Real sky dome failed native loading");
    for (const auto &material : resource.stageSky->Data().materials)
        Require(material.doubleSided, "Opening sky lost its two-sided material policy");
    for (const auto &mesh : resource.stageSky->Data().meshes)
        Require(mesh.normals.empty() && !mesh.colors.empty() && mesh.colors.front().x == static_cast<float>(208.0 / 255.0),
            "Sky preparation changed its zero-normal light baseline");
    dome.DestroyRes();
    // Open-field skies show the physical atmosphere; rain, boss, opening and
    // fantasy skies stay painted.
    for(unsigned int index = 0; index < 35; ++index)
    {
        const bool painted = index == 7 || (index >= 17 && index <= 22) || (index >= 26 && index <= 28);
        Require(sky.PhysicalSky(index) == !painted, "A sky block's physical or painted mode changed");
    }
    Require(SkyLayerRoleFromName("Effect\\Sky\\Sky02\\night\\02nightsun.ase") == SkyLayerRole::Moon &&
        SkyLayerRoleFromName("Effect\\Sky\\Sky02\\day\\02daysun.ase") == SkyLayerRole::Sun &&
        SkyLayerRoleFromName("Effect\\Sky\\lostsky\\skyhill.ase") == SkyLayerRole::Hill &&
        SkyLayerRoleFromName("Effect\\Sky\\lostsky\\evening.ase") == SkyLayerRole::Clouds &&
        SkyLayerRoleFromName("Effect\\Sky\\sky07\\night\\07nightmak_16.ase") == SkyLayerRole::Other &&
        SkyLayerRoleFromName("Effect\\Sky\\space_mo_day.ase") == SkyLayerRole::Space &&
        SkyLayerRoleFromKeyword("HAZE") == SkyLayerRole::Haze, "Sky layer roles changed");
    sky.TestModeFlag = FALSE;
    sky.SetDrawIndex(6, FIELD_BACKIMAGE_NIGHT);
    WeatherMode = 0;
    Require(sky.ApplyOutdoorLighting(1400) && DarkLevel == 145,
        "Real clear-night sky profile failed");
    sky.SetDrawIndex(7, FIELD_BACKIMAGE_RAIN);
    Require(sky.GetDarkLight() == 1, "Rain fixture no longer contains the daylight darkness");
    for(int weather : {1, 2})
    {
        WeatherMode = weather;
        Require(sky.ApplyOutdoorLighting(1410) && DarkLevel == 145,
            "Cloud/rain dome extinguished the real map's night lamps");
    }
    // Clock changes while the visual dome remains rain must still change light.
    Require(sky.ApplyOutdoorLighting(240), "Rainy dawn did not use the map profile");
    Require(sky.ApplyOutdoorLighting(250) && DarkLevel == 1,
        "Rain retained the night profile after dawn");
    field->State = FIELD_STATE_DUNGEON;
    DarkLevel = 200;
    Require(!sky.ApplyOutdoorLighting(720) && DarkLevel == 200,
        "Weather lighting replaced the authored interior override");
    field->State = FIELD_STATE_FOREST;
    sky.SetDrawIndex(22, 0x80);
    Require(!sky.ApplyOutdoorLighting(720), "Opening sky was treated as outdoor weather");
    actor->OnStageField = -1;
    Require(!sky.ApplyOutdoorLighting(720), "Invalid stage index accepted");
    std::puts("Real sky profiles: clear/cloud/rain night, rainy dawn and overrides passed.");
    return 0;
}
