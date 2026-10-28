#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "RobeFixtures.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
void Require(bool condition, const std::string& message)
{
    if (!condition) throw std::runtime_error(message);
}
bool Near(float actual, float expected)
{
    return std::abs(actual - expected) < .002f;
}
bool Within(float actual, float minimum, float maximum)
{
    return actual >= minimum - .002f && actual <= maximum + .002f;
}
void CheckGenerated(const sITEMINFO& item, const RobeFixtures::Expected& row)
{
    const std::string code = row.category;
    Require(item.CODE == row.code && item.Defence >= row.defenseMin && item.Defence <= row.defenseMax,
        "Generated robe defense: " + code);
    Require(Within(item.fAbsorb, row.absorbMin, row.absorbMax), "Generated robe absorption: " + code);
    // The base absorption sampler uses one-decimal steps, without .099 offsets.
    const float steps = (item.fAbsorb - row.absorbMin) * 10.f;
    Require(Near(steps, std::round(steps)), "Robe absorption lost its decimal grid: " + code);
    Require(item.Level == row.level && item.Weight == row.weight &&
        item.Durability[1] >= 140 && item.Durability[1] <= 160 &&
        item.Durability[0] >= item.Durability[1] / 2 && item.Durability[0] <= item.Durability[1],
        "Generated robe level, weight or durability: " + code);
    for (int index : {sITEMINFO_BIONIC, sITEMINFO_FIRE, sITEMINFO_ICE, sITEMINFO_LIGHTING, sITEMINFO_POISON})
    {
        const bool fire = index == sITEMINFO_FIRE;
        Require(item.Resistance[index] >= (fire ? row.fireMin : row.resistanceMin) &&
            item.Resistance[index] <= (fire ? row.fireMax : row.resistanceMax),
            "Generated robe resistance: " + code);
    }
    Require(item.fIncrease_Life == 0 && item.JobItem.Lev_Life == 0,
        "Conditional robe set bonus became unconditional HP: " + code);
    Require(item.fMana_Regen == 0, "Robe specialization mana regen became unconditional: " + code);
#ifdef _W_SERVER
    Require(CheckItemForm(const_cast<sITEMINFO*>(&item)) != 0, "Robe item authentication: " + code);
#endif
}
}

int RunWikiRobesTests()
{
    Require(Priston::Items::InitializeItemTable(), "Item catalogue initialization failed");
    struct RestoreDirectory
    {
        std::filesystem::path path;
        ~RestoreDirectory() { std::error_code error; std::filesystem::current_path(path, error); }
    } restoreDirectory{std::filesystem::current_path()};
    // GetDirectoryFromFile recognizes backslashes only. Parsing a basename from
    // OpenItem keeps the existing linked name/*.zhoon path contract on both hosts.
    std::filesystem::current_path(restoreDirectory.path / "GameServer" / "OpenItem");
    const int previousNotItemSpecial = NotItemSpecial;
    struct RestoreSpecialFlag
    {
        int value;
        ~RestoreSpecialFlag() { NotItemSpecial = value; }
    } restoreSpecial{previousNotItemSpecial};

    for (const auto& row : RobeFixtures::Added)
    {
        const std::string code = row.category;
        const int index = GetSinItemNumFromCode(row.code);
        Require(index >= 0, "Unregistered robe: " + code);
        const auto& metadata = sItem[index];
        Require(std::strcmp(metadata.LastCategory, row.category) == 0 &&
            std::strcmp(metadata.ItemNameIndex, row.name) == 0 &&
            lstrcmpi(metadata.DorpItem, row.category) == 0 &&
            std::strcmp(metadata.ItemFilePath, "Defense") == 0 &&
            metadata.Class == ITEM_CLASS_ARMOR && metadata.SetModelPosi == INVENTORY_POS_ARMOR &&
            metadata.w == ITEMSIZE * 3 && metadata.h == ITEMSIZE * 4 && metadata.SoundIndex == SIN_SOUND_ARMOR,
            "Robe inventory/drop metadata: " + code);

        auto definition = std::make_unique<sDEF_ITEMINFO>();
        std::string path = code + ".txt";
        Require(DecodeItemInfo(path.data(), definition.get()) != 0, "Robe OpenItem decode: " + code);
        const auto& def = *definition;
        Require(def.Item.CODE == row.code && std::strcmp(def.Item.ItemName, row.name) == 0,
            "Robe decoded identity/name: " + code);
        Require(def.Item.Level == row.level && def.Item.Spirit == row.spirit && def.Item.Talent == row.talent &&
            def.Item.Strength == 0 && def.Item.Dexterity == 0 && def.Item.Health == 0,
            "Robe base requirements: " + code);
        Require(def.Item.Weight == row.weight && def.Item.Price == row.price &&
            def.sDurability[0] == 140 && def.sDurability[1] == 160,
            "Robe economy/durability: " + code);
        Require(def.sDefence[0] == row.defenseMin && def.sDefence[1] == row.defenseMax &&
            Near(def.fAbsorb[0], row.absorbMin) && Near(def.fAbsorb[1], row.absorbMax + .099f),
            "Robe wiki defense/absorption ranges: " + code);
        Require(def.sSpecial_Defence[0] == row.specialDefenseMin && def.sSpecial_Defence[1] == row.specialDefenseMax &&
            Near(def.fSpecial_Absorb[0], row.specialAbsorbMin) && Near(def.fSpecial_Absorb[1], row.specialAbsorbMax) &&
            Near(def.fSpecial_Mana_Regen[0], row.manaMin) && Near(def.fSpecial_Mana_Regen[1], row.manaMax),
            "Robe wiki specialization ranges: " + code);
        Require(def.JobBitCodeRandomCount == 3 && def.dwJobBitCode_Random[0] == JOB_CODE_PRIEST &&
            def.dwJobBitCode_Random[1] == JOB_CODE_MAGICIAN && def.dwJobBitCode_Random[2] == JOB_CODE_SHAMAN,
            "Robe specialization pool: " + code);
        for (int resistance = 0; resistance < 8; ++resistance)
        {
            const bool fire = resistance == sITEMINFO_FIRE;
            const bool active = resistance == sITEMINFO_BIONIC || fire || resistance == sITEMINFO_ICE ||
                resistance == sITEMINFO_LIGHTING || resistance == sITEMINFO_POISON;
            Require(def.sResistance[resistance][0] == (active ? (fire ? row.fireMin : row.resistanceMin) : 0) &&
                def.sResistance[resistance][1] == (active ? (fire ? row.fireMax : row.resistanceMax) : 0),
                "Robe wiki resistance ranges: " + code);
        }

        for (int roll = 0; roll < 128; ++roll)
        {
            sITEMINFO plain{};
            NotItemSpecial = 1;
            Require(CreateDefItem(&plain, definition.get(), 0) != 0, "Plain robe generation: " + code);
            CheckGenerated(plain, row);
            Require(plain.JobCodeMask == 0 && plain.Price == row.price && plain.Spirit == row.spirit &&
                plain.Talent == row.talent && plain.JobItem.Add_Defence == 0 && plain.JobItem.Add_fAbsorb == 0 &&
                plain.JobItem.Per_Mana_Regen == 0, "Plain robe received specialization: " + code);
            for (int job : {JOBCODE_PRIESTESS, JOBCODE_MAGICIAN})
            {
                sITEMINFO specialized{};
                NotItemSpecial = 0;
                Require(CreateDefItem(&specialized, definition.get(), job) != 0, "Specialized robe generation: " + code);
                CheckGenerated(specialized, row);
                Require(specialized.JobCodeMask == (job == JOBCODE_PRIESTESS ? JOB_CODE_PRIEST : JOB_CODE_MAGICIAN) &&
                    specialized.Price == row.price + row.price / 5 &&
                    specialized.JobItem.Add_Defence >= row.specialDefenseMin &&
                    specialized.JobItem.Add_Defence <= row.specialDefenseMax &&
                    Within(specialized.JobItem.Add_fAbsorb, row.specialAbsorbMin, row.specialAbsorbMax) &&
                    Within(specialized.JobItem.Per_Mana_Regen, row.manaMin, row.manaMax),
                    "Robe specialization generation: " + code);
                // The existing generation contract revises Priestess/Magician requirements.
                Require(specialized.Spirit >= row.spirit + row.spirit * 15 / 100 &&
                    specialized.Spirit <= row.spirit + row.spirit * (job == JOBCODE_PRIESTESS ? 20 : 25) / 100 &&
                    specialized.Talent >= row.talent - row.talent * 15 / 100 &&
                    specialized.Talent <= row.talent - row.talent * 10 / 100,
                    "Robe specialized requirement revision: " + code);
            }
        }
    }
    std::cout << "Eight wiki robes: registration, parser ranges, plain/class generation and conditional bonuses passed.\n";
    return 0;
}
