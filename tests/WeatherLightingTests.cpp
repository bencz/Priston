#include "common.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "game/world/field.h"
#include "presentation/environment/HoSky.h"
#include "core/CpuFeatures.h"
#include "smLib3d/smFileFormat.h"
#include <cstdio>
#include <memory>
#include <stdexcept>

namespace
{
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}
}

int RunWeatherLightingTests()
{
    // Exercise HoSky's production parser/profile lookup, without rendering,
    // networking or modifying the sky/model assets. Each CTest has its own process.
    Priston::InitializeCpuFeatures();
    initSinCos();
    Priston::LegacyLoadScope load;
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
