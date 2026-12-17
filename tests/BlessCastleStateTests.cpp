#include "core/AngleTables.h"
#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "game/world/field.h"
#include "Server/onserver.h"

#include <cstdio>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

int rsLoadCastleInfo();
int rsSaveCastleInfo();

namespace
{
void Require(bool ok, const std::string &message)
{
    if (!ok) throw std::runtime_error(message);
}
} // namespace

// BlessCastle.dat stores the castle structure with its two pointers written as null. When
// a player's login reloads it, the saved state must load while the damage
// list and Valhalla tower of this process stay: the saved addresses belong to
// the process that wrote the file, and ending the siege deletes the list.
int RunBlessCastleStateTests()
{
    std::unique_ptr<STG_AREA[]> areas;
    STG_AREA *const previousAreas = StageArea;
    if (!StageArea)
    {
        areas.reset(new STG_AREA[STAGE_AREA_MAX]);
        StageArea = areas.get();
    }
    const DWORD previousActive = StageArea[rsCASTLE_FIELD].dwActiveMode;
    StageArea[rsCASTLE_FIELD].dwActiveMode = TRUE;
    struct Restore
    {
        STG_AREA *areas;
        DWORD active;
        ~Restore()
        {
            StageArea[rsCASTLE_FIELD].dwActiveMode = active;
            StageArea = areas;
            std::error_code ignored;
            std::filesystem::remove("BlessCastle.dat", ignored);
        }
    } restore{previousAreas, previousActive};

    rsBLESS_CASTLE saved{};
    saved.CastleMode = 3;
    saved.dwMasterClan = 4321;
    saved.Tax = 7;
    saved.lpAttackDamageList = reinterpret_cast<ATTACK_DAMAGE_LIST *>(0x1b9bb9996f0ull);
    saved.lpChar_ValhallaTower = reinterpret_cast<smCHAR *>(0x1b9bb990000ull);
    {
        FILE *file = std::fopen("BlessCastle.dat", "wb");
        Require(file != nullptr, "cannot write BlessCastle.dat");
        std::fwrite(&saved, sizeof(saved), 1, file);
        std::fclose(file);
    }
    auto live = std::make_unique<ATTACK_DAMAGE_LIST[]>(1);
    rsBlessCastle = {};
    rsBlessCastle.lpAttackDamageList = live.get();
    Require(rsLoadCastleInfo() != 0, "the castle state did not load");
    Require(rsBlessCastle.CastleMode == 3 && rsBlessCastle.dwMasterClan == 4321 && rsBlessCastle.Tax == 7,
        "the saved castle state was not restored");
    Require(rsBlessCastle.lpAttackDamageList == live.get() && rsBlessCastle.lpChar_ValhallaTower == nullptr,
        "the saved file replaced this process's damage list or Valhalla tower");
    rsBlessCastle.lpChar_ValhallaTower = reinterpret_cast<smCHAR *>(0x1b9bb990000ull);
    Require(rsSaveCastleInfo() != 0, "the castle state did not save");
    rsBLESS_CASTLE written{};
    {
        FILE *file = std::fopen("BlessCastle.dat", "rb");
        Require(file && std::fread(&written, sizeof(written), 1, file) == 1, "the saved castle state cannot be read");
        std::fclose(file);
    }
    Require(written.dwMasterClan == 4321 && !written.lpAttackDamageList && !written.lpChar_ValhallaTower,
        "the castle state was saved with this process's addresses");
    rsBlessCastle = {};
    std::cout << "Bless Castle state reloads without foreign pointers\n";
    return 0;
}
