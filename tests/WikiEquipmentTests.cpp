#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/items/ItemTable.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
struct Range { float min; float max; };
struct Fixture
{
    const char* category;
    DWORD code;
    int level, strength, spirit, talent, dexterity;
    Range defense, absorb, resistance, fire, specialDefense, specialAbsorb;
    Range block, speed, specialSpeed;
    float specialBlock;
};

// Independent transcription of the official ESCUDOS, LUVAS and BOTAS tables.
// Regional Cronus-server duplicates and conditional set bonuses are not base stats.
const Fixture fixtures[] = {
    {"DS124",sinDS1|sin24,108,135,0,75,0,{234,254},{14.2f,14.5f},{3,6},{3,6},{44,50},{1.3f,1.7f},{18,21},{},{},5},
    {"DS125",sinDS1|sin25,118,140,0,75,0,{246,266},{15.2f,15.5f},{3,6},{3,6},{47,54},{1.4f,1.8f},{19,22},{},{},5},
    {"DS126",sinDS1|sin26,123,145,0,80,0,{258,278},{16.2f,16.5f},{3,6},{3,6},{50,57},{1.5f,1.9f},{19,23},{},{},5},
    {"DS127",sinDS1|sin27,130,150,0,80,0,{270,290},{17.2f,17.5f},{3,6},{3,6},{53,60},{1.6f,2.0f},{19,24},{},{},6},
    {"DS128",sinDS1|sin28,140,155,0,80,0,{282,302},{18.2f,18.5f},{3,6},{3,6},{56,63},{1.7f,2.1f},{20,25},{},{},6},
    {"DS155",sinDS1|sin55,165,160,0,85,0,{294,314},{19.2f,19.5f},{3,6},{3,6},{58,66},{1.8f,2.2f},{21,26},{},{},6},
    {"DS129",sinDS1|sin29,172,165,0,90,0,{306,326},{20.2f,20.5f},{2,5},{4,7},{62,69},{1.9f,2.3f},{22,27},{},{},6},
    {"DG124",sinDG1|sin24,108,105,40,83,80,{173,190},{12.1f,12.4f},{5,8},{5,8},{57,64},{.9f,1.2f},{},{},{},0},
    {"DG125",sinDG1|sin25,118,100,40,83,83,{183,200},{13.1f,13.4f},{5,8},{5,8},{60,68},{1,1.3f},{},{},{},0},
    {"DG126",sinDG1|sin26,123,100,40,83,83,{249,266},{14.1f,14.4f},{5,8},{5,8},{63,71},{1.1f,1.4f},{},{},{},0},
    {"DG127",sinDG1|sin27,130,100,40,83,83,{321,335},{15.1f,15.4f},{5,8},{5,8},{66,74},{1.2f,1.5f},{},{},{},0},
    {"DG128",sinDG1|sin28,140,100,40,83,83,{390,404},{16.1f,16.4f},{5,8},{5,8},{69,77},{1.3f,1.6f},{},{},{},0},
    {"DG129",sinDG1|sin29,165,105,45,86,86,{459,473},{17.1f,17.4f},{5,8},{5,8},{72,80},{1.4f,1.7f},{},{},{},0},
    {"DG131",sinDG1|sin31,172,110,45,89,89,{528,542},{27.1f,27.4f},{4,7},{6,9},{75,83},{1.5f,1.8f},{},{},{},0},
    {"DG130",sinDG1|sin30,120,100,70,80,80,{270,300},{37,40},{5,8},{5,8},{70,90},{1.5f,2},{},{},{},0},
    {"DB124",sinDB1|sin24,108,95,40,0,95,{179,191},{14.4f,14.9f},{4,7},{4,7},{},{.9f,1.3f},{},{4,4.4f},{.8f,1.4f},0},
    {"DB125",sinDB1|sin25,118,100,40,0,100,{189,201},{15.4f,15.9f},{4,7},{4,7},{},{1,1.4f},{},{4.1f,4.5f},{.9f,1.5f},0},
    {"DB126",sinDB1|sin26,123,100,40,0,100,{255,267},{16.4f,16.9f},{4,7},{4,7},{},{1.1f,1.5f},{},{4.2f,4.6f},{1,1.6f},0},
    {"DB127",sinDB1|sin27,130,100,40,0,100,{324,336},{17.4f,17.9f},{4,7},{4,7},{},{1.2f,1.6f},{},{4.3f,4.7f},{1.1f,1.7f},0},
    {"DB128",sinDB1|sin28,140,100,40,0,100,{393,405},{18.4f,18.9f},{4,7},{4,7},{},{1.3f,1.7f},{},{4.4f,4.8f},{1.2f,1.8f},0},
    {"DB129",sinDB1|sin29,165,105,45,0,105,{462,474},{19.4f,19.9f},{4,7},{4,7},{},{1.4f,1.8f},{},{4.5f,4.9f},{1.3f,1.9f},0},
    {"DB144",sinDB1|sin44,172,110,45,0,110,{531,543},{29.4f,29.9f},{3,6},{6,9},{},{1.5f,1.9f},{},{4.7f,5.1f},{1.4f,2},0},
    {"DB150",sinDB1|sin50,105,100,70,0,100,{200,210},{17.5f,20.5f},{3,6},{3,6},{},{1.3f,2},{},{15,15},{2,2},0},
};

void Require(bool valid, const std::string& message)
{
    if (!valid) throw std::runtime_error(message);
}

bool Near(float actual, float expected) { return std::abs(actual - expected) < .001f; }
bool Within(float actual, Range expected)
{
    return actual >= expected.min - .001f && actual <= expected.max + .001f;
}
template<class T> bool Equal(const T (&actual)[2], Range expected)
{
    return Near(static_cast<float>(actual[0]), expected.min) &&
        Near(static_cast<float>(actual[1]), expected.max);
}
}

int RunWikiEquipmentTests()
{
    Require(Priston::Items::InitializeItemTable(), "Equipment catalogue initialization failed");
    const auto originalDirectory = std::filesystem::current_path();
    struct RestoreDirectory
    {
        std::filesystem::path path;
        ~RestoreDirectory() { std::error_code error; std::filesystem::current_path(path, error); }
    } restore{originalDirectory};
    // Both role hosts start in tests/assets_test/Server. Only definition text is read.
    std::filesystem::current_path(originalDirectory / "GameServer" / "OpenItem");

    for (const auto& expected : fixtures)
    {
        const std::string label = expected.category;
        auto def = std::make_unique<sDEF_ITEMINFO>();
        auto path = Priston::Platform::ResolveCaseInsensitivePath(label + ".txt");
        Require(DecodeItemInfo(path.data(), def.get()) != 0, label + ": decode failed");
        int index = -1;
        int matches = 0;
        for (int i = 0; i < MAX_ITEM; ++i)
            if (sItem[i].CODE == expected.code) { index = i; ++matches; }
        Require(matches == 1 && def->Item.CODE == expected.code, label + ": CODE missing or duplicated");
        Require(std::strcmp(sItem[index].LastCategory, expected.category) == 0,
            label + ": content identifier differs");
        const bool shield = (expected.code & sinITEM_MASK2) == sinDS1;
        const bool boots = (expected.code & sinITEM_MASK2) == sinDB1;
        Require(sItem[index].Class == (shield ? ITEM_CLASS_SHIELDS : boots ? ITEM_CLASS_BOOTS : ITEM_CLASS_GLOVES) &&
            sItem[index].w == ITEMSIZE * 2 && sItem[index].h == ITEMSIZE * (shield ? 4 : 2) &&
            sItem[index].SetModelPosi == (shield ? INVENTORY_POS_LHAND : 0),
            label + ": catalogue equip metadata differs");
        Require(std::strcmp(sItem[index].ItemNameIndex, def->Item.ItemName) == 0,
            label + ": English locale name differs");
        Require(def->Item.Level == expected.level && def->Item.Strength == expected.strength &&
            def->Item.Spirit == expected.spirit && def->Item.Talent == expected.talent &&
            def->Item.Dexterity == expected.dexterity, label + ": requirements differ");
        Require(Equal(def->sDefence, expected.defense) && Equal(def->fAbsorb, expected.absorb) &&
            Equal(def->fBlock_Rating, expected.block) && Equal(def->fSpeed, expected.speed),
            label + ": base ranges differ");
        Require(Equal(def->sSpecial_Defence, expected.specialDefense) &&
            Equal(def->fSpecial_Absorb, expected.specialAbsorb) &&
            Equal(def->fSpecial_fSpeed, expected.specialSpeed) &&
            Near(def->Item.JobItem.Add_fBlock_Rating, expected.specialBlock),
            label + ": specialization ranges differ");
        for (int resistance = 0; resistance < 8; ++resistance)
        {
            const Range range = resistance == sITEMINFO_FIRE ? expected.fire :
                (resistance == sITEMINFO_BIONIC || resistance == sITEMINFO_ICE ||
                 resistance == sITEMINFO_LIGHTING || resistance == sITEMINFO_POISON ? expected.resistance : Range{});
            Require(Equal(def->sResistance[resistance], range), label + ": resistance index differs");
        }
        Require(def->Item.Price > 0 && def->Item.Weight > 0 && def->sDurability[0] > 0,
            label + ": economic/durability fields missing");
        if (expected.code == (sinDS1 | sin55))
            Require(def->Item.Price == 2620000 && def->Item.Weight == 141 &&
                Equal(def->sDurability, {250, 300}), label + ": approved DS128 defaults differ");
        if (expected.code == (sinDB1 | sin44))
            Require(def->Item.Price == 950000 && def->Item.Weight == 66 &&
                Equal(def->sDurability, {205, 215}), label + ": approved DB129 defaults differ");
        Require(def->JobBitCodeRandomCount > 0, label + ": no supported specialization pool");

        for (int roll = 0; roll < 64; ++roll)
        {
            sITEMINFO item{};
            Require(CreateDefItem(&item, def.get(), JOBCODE_MECHANICIAN) != 0,
                label + ": generation failed");
            Require(item.CODE == expected.code && Within(static_cast<float>(item.Defence), expected.defense) &&
                Within(item.fAbsorb, expected.absorb) && Within(item.fBlock_Rating, expected.block) &&
                Within(item.fSpeed, expected.speed), label + ": generated base stats out of bounds");
            Require(item.JobCodeMask == JOB_CODE_MECHANICIAN &&
                Within(static_cast<float>(item.JobItem.Add_Defence), expected.specialDefense) &&
                Within(item.JobItem.Add_fAbsorb, expected.specialAbsorb) &&
                Within(item.JobItem.Add_fSpeed, expected.specialSpeed) &&
                Near(item.JobItem.Add_fBlock_Rating, expected.specialBlock),
                label + ": generated specialization out of bounds");
            for (int resistance = 0; resistance < 8; ++resistance)
                Require(Within(static_cast<float>(item.Resistance[resistance]),
                    {static_cast<float>(def->sResistance[resistance][0]),
                     static_cast<float>(def->sResistance[resistance][1])}),
                    label + ": generated resistance out of bounds");
            Require(item.fIncrease_Life == 0 && item.fIncrease_Mana == 0 && item.fIncrease_Stamina == 0 && item.fLife_Regen == 0 &&
                item.fMana_Regen == 0 && item.fStamina_Regen == 0,
                label + ": conditional set bonus leaked into base stats");
        }
    }
    std::cout << "23 wiki equipment definitions and specialization generation passed.\n";
    return 0;
}
