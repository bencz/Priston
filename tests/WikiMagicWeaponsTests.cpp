#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "WikiMagicWeaponsFixtures.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
void Require(bool valid, const std::string& message)
{
    if (!valid) throw std::runtime_error(message);
}
bool Near(float actual, float expected) { return std::abs(actual - expected) < .001f; }
bool Within(float value, float minimum, float maximum)
{
    return value >= minimum - .001f && value <= maximum + .001f;
}
void CheckGenerated(sITEMINFO& item, const WikiMagicWeaponsFixtures::Expected& row)
{
    const std::string category = row.category;
    Require(item.CODE == row.code && std::strcmp(item.ItemName, row.name) == 0,
        "Weapon generated identity: " + category);
    Require(item.Damage[0] >= row.damage[0] && item.Damage[0] <= row.damage[1] &&
        item.Damage[1] >= row.damage[2] && item.Damage[1] <= row.damage[3],
        "Weapon independent minimum/maximum damage rolls: " + category);
    Require(item.Attack_Rating >= row.attack[0] && item.Attack_Rating <= row.attack[1] &&
        item.Critical_Hit == row.critical && item.Attack_Speed == 8 &&
        item.Shooting_Range == row.range && Near(item.fBlock_Rating, float(row.block)),
        "Weapon generated attack properties: " + category);
    Require(item.Level == row.level && item.Weight == row.weight &&
        item.Durability[1] >= row.durability[0] && item.Durability[1] <= row.durability[1] &&
        item.Durability[0] >= item.Durability[1] / 2 && item.Durability[0] <= item.Durability[1],
        "Weapon generated durability/weight/level: " + category);
    Require(item.fIncrease_Life == 0 && item.JobItem.Lev_Life == 0,
        "Conditional weapon set bonus became unconditional HP: " + category);
    Require(item.fMana_Regen == 0 && item.fMagic_Mastery == 0,
        "Weapon specialization became unconditional magic/regen: " + category);
#ifdef _W_SERVER
    Require(CheckItemForm(&item) != 0, "Weapon item authentication: " + category);
#endif
}
}

int RunWikiMagicWeaponsTests()
{
    Require(Priston::Items::InitializeItemTable(), "Catalogue initialization failed");
    struct RestoreState
    {
        std::filesystem::path directory;
        int notItemSpecial;
        ~RestoreState()
        {
            std::error_code error;
            std::filesystem::current_path(directory, error);
            NotItemSpecial = notItemSpecial;
        }
    } restore{std::filesystem::current_path(), NotItemSpecial};
    std::filesystem::current_path(restore.directory / "GameServer" / "OpenItem");

    // A wand shares sinWM1 with staves but remains one-handed. New wiki cards
    // below explicitly identify two hands; category alone is not this rule.
    const int wandIndex = GetSinItemNumFromCode(sinWM1 | sin26);
    Require(wandIndex >= 0 && sItem[wandIndex].Class == ITEM_CLASS_WEAPON_ONE &&
        sItem[wandIndex].SetModelPosi == INVENTORY_POS_RHAND &&
        sItem[wandIndex].WeaponClass == ITEM_WEAPONCLASS_CASTING,
        "Existing Freyja Wand handedness changed");

    for (const auto& row : WikiMagicWeaponsFixtures::Added)
    {
        const std::string category = row.category;
        const bool magic = (row.code & sinITEM_MASK2) == sinWM1;
        const int index = GetSinItemNumFromCode(row.code);
        Require(index >= 0, "Missing wiki weapon: " + category);
        const auto& metadata = sItem[index];
        Require(std::strcmp(metadata.LastCategory, row.category) == 0 &&
            std::strcmp(metadata.ItemNameIndex, row.name) == 0 &&
            std::strcmp(metadata.DorpItem, row.category) == 0 &&
            std::strcmp(metadata.ItemFilePath, "Weapon") == 0 &&
            metadata.Class == ITEM_CLASS_WEAPON_TWO && metadata.SetModelPosi == INVENTORY_POS_RHAND &&
            metadata.WeaponClass == (magic ? ITEM_WEAPONCLASS_CASTING : ITEM_WEAPONCLASS_NOT_SHOOTING) &&
            metadata.SoundIndex == (magic ? SIN_SOUND_STAFF : SIN_SOUND_POLES) &&
            metadata.w == ITEMSIZE * 2 && metadata.h == ITEMSIZE * 4,
            "Wiki weapon inventory/handedness metadata: " + category);

        auto definition = std::make_unique<sDEF_ITEMINFO>();
        std::string path = category + ".txt";
        Require(DecodeItemInfo(path.data(), definition.get()) != 0, "Weapon OpenItem decode: " + category);
        const auto& def = *definition;
        Require(def.Item.CODE == row.code && std::strcmp(def.Item.ItemName, row.name) == 0,
            "Weapon parsed identity/name chain: " + category);
        for (int damage = 0; damage != 4; ++damage)
            Require(def.sDamage[damage] == row.damage[damage], "Weapon four-field damage definition: " + category);
        Require(def.sAttack_Rating[0] == row.attack[0] && def.sAttack_Rating[1] == row.attack[1] &&
            def.Item.Critical_Hit == row.critical && def.Item.Attack_Speed == 8 &&
            def.Item.Shooting_Range == row.range && Near(def.fBlock_Rating[0], float(row.block)) &&
            Near(def.fBlock_Rating[1], float(row.block)), "Weapon wiki attack fields: " + category);
        Require(def.Item.Level == row.level && def.Item.Strength == row.strength &&
            def.Item.Spirit == row.spirit && def.Item.Talent == row.talent &&
            def.Item.Dexterity == 0 && def.Item.Health == 0, "Weapon requirements: " + category);
        Require(def.Item.Price == row.price && def.Item.Weight == row.weight &&
            def.sDurability[0] == row.durability[0] && def.sDurability[1] == row.durability[1],
            "Weapon preserved/provisional economy and durability: " + category);
        Require(def.Item.JobItem.Add_Attack_Speed == 1 && def.Item.JobItem.Add_Critical_Hit == row.specialCritical,
            "Weapon specialization speed/critical: " + category);
        if (magic)
        {
            Require(Near(def.fSpecial_Magic_Mastery[0], row.magic[0]) && Near(def.fSpecial_Magic_Mastery[1], row.magic[1]) &&
                Near(def.fSpecial_Mana_Regen[0], row.mana[0]) && Near(def.fSpecial_Mana_Regen[1], row.mana[1]),
                "Staff exact wiki specialization ranges: " + category);
            Require(def.JobBitCodeRandomCount == 2 &&
                ((def.dwJobBitCode_Random[0] | def.dwJobBitCode_Random[1]) == (JOB_CODE_MAGICIAN | JOB_CODE_PRIEST)),
                "Staff specialization pool: " + category);
        }
        else
        {
            Require(def.Item.JobCodeMask == JOB_CODE_PIKEMAN &&
                def.Item.JobItem.Lev_Damage[0] == 0 && def.Item.JobItem.Lev_Damage[1] == 6 &&
                def.Lev_Attack_Rating[0] == 1 && def.Lev_Attack_Rating[1] == 3,
                "Scythe level-based specialization divisors: " + category);
        }
        for (int roll = 0; roll != 128; ++roll)
        {
            sITEMINFO plain{};
            NotItemSpecial = 1;
            Require(CreateDefItem(&plain, definition.get(), 0) != 0, "Plain weapon generation: " + category);
            CheckGenerated(plain, row);
            Require(plain.JobCodeMask == 0 && plain.Price == row.price &&
                plain.Strength == row.strength && plain.Spirit == row.spirit && plain.Talent == row.talent &&
                plain.JobItem.Add_Attack_Speed == 0 && plain.JobItem.Add_Critical_Hit == 0 &&
                plain.JobItem.Add_fMagic_Mastery == 0 && plain.JobItem.Per_Mana_Regen == 0,
                "Plain weapon received specialization: " + category);

            sITEMINFO specialized{};
            NotItemSpecial = 0;
            Require(CreateDefItem(&specialized, definition.get(), magic ? JOBCODE_MAGICIAN : JOBCODE_PIKEMAN) != 0,
                "Specialized weapon generation: " + category);
            CheckGenerated(specialized, row);
            Require(specialized.JobCodeMask == (magic ? JOB_CODE_MAGICIAN : JOB_CODE_PIKEMAN) &&
                specialized.Price == row.price + row.price / 5 && specialized.JobItem.Add_Attack_Speed == 1 &&
                specialized.JobItem.Add_Critical_Hit == row.specialCritical,
                "Generated weapon specialization identity/bonuses: " + category);
            if (magic)
                Require(Within(specialized.JobItem.Add_fMagic_Mastery, row.magic[0], row.magic[1]) &&
                    Within(specialized.JobItem.Per_Mana_Regen, row.mana[0], row.mana[1]),
                    "Generated staff exact specialization limits: " + category);
            else
                Require(specialized.JobItem.Lev_Damage[0] == 0 && specialized.JobItem.Lev_Damage[1] == 6 &&
                    specialized.JobItem.Lev_Attack_Rating >= 1 && specialized.JobItem.Lev_Attack_Rating <= 3,
                    "Generated scythe level-based specialization: " + category);
        }
    }
    std::cout << "Fourteen wiki staves/scythes: metadata, four-field damage, parser and generation passed.\n";
    return 0;
}
