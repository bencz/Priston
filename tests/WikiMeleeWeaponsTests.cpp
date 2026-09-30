#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/items/ItemTable.h"
#include "game/world/playsub.h"
#include "WikiMeleeWeaponsFixtures.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
struct Stats
{
    const char* name;
    int damage[4];
    int rating[2];
    int critical, block, level, strength, spirit, talent;
    int damageDivisor, specialCritical, specialSpeed;
};
// Standard-server wiki cards, in Added order. The hand pictogram on every one
// of these cards is ImgTwoHand.png, and the inventory image is 44 by 88 pixels.
constexpr Stats expectedStats[] = {
    {"Black Sword",{94,97,114,118},{199,223},23,16,115,210,40,100,6,6,1},
    {"Mythology Sword",{102,105,122,126},{211,235},23,16,118,210,40,95,6,6,1},
    {"Deadly Sword",{114,117,135,138},{223,247},23,16,123,217,40,100,6,6,1},
    {"Flame Sword",{126,129,147,150},{235,259},23,16,130,224,40,100,6,6,1},
    {"Verus Sword",{138,141,159,162},{247,271},23,16,140,231,40,100,6,6,1},
    {"Abyssal Sword",{162,165,183,186},{259,283},24,17,165,238,45,110,6,7,1},
    {"Verthex Sword",{195,198,217,220},{271,295},24,17,172,245,50,115,6,7,1},
    {"Black Axe",{104,107,116,119},{228,238},22,13,115,214,0,100,7,4,0},
    {"Mythology Axe",{114,117,126,129},{242,252},22,13,118,214,0,95,7,4,0},
    {"Deadly Axe",{124,127,136,139},{254,264},22,13,123,221,0,100,7,4,0},
    {"Flame Axe",{136,139,148,151},{268,278},22,13,130,228,0,100,7,4,0},
    {"Verus Axe",{148,151,160,163},{282,292},22,13,140,235,0,100,7,4,0},
    {"Abyssal Axe",{172,175,184,187},{296,306},23,15,165,242,0,110,7,5,0},
    {"Verthex Axe",{206,209,218,221},{310,320},23,15,172,249,0,115,7,5,0},
    {"Black Hammer",{101,104,118,121},{229,238},22,15,115,175,0,100,7,5,1},
    {"Mythology Hammer",{112,116,124,126},{241,249},22,15,118,175,0,95,7,5,1},
    {"Deadly Hammer",{124,127,137,140},{255,264},22,15,123,182,0,100,7,5,1},
    {"Flame Hammer",{136,139,149,152},{269,278},22,15,130,189,0,100,7,5,1},
    {"Verus Hammer",{150,153,163,166},{281,290},22,15,140,196,0,100,7,5,1},
    {"Abyssal Hammer",{178,181,191,194},{293,302},23,16,165,203,0,110,7,6,1},
    {"Verthex Hammer",{214,217,228,231},{305,314},23,16,172,210,0,115,6,7,1},
};
static_assert(std::size(expectedStats) == std::size(WikiMeleeWeaponsFixtures::Added));

void Require(bool condition, const std::string& message)
{
    if (!condition) throw std::runtime_error(message);
}
bool Near(float value, float expected) { return std::abs(value - expected) < .001f; }
bool Within(int value, int min, int max) { return value >= min && value <= max; }
}

int RunWikiMeleeWeaponsTests()
{
    Require(Priston::Items::InitializeItemTable(), "Melee item table initialization failed");
    const auto originalDirectory = std::filesystem::current_path();
    struct RestoreDirectory
    {
        std::filesystem::path path;
        int noSpecial;
        ~RestoreDirectory()
        {
            std::error_code error;
            std::filesystem::current_path(path, error);
            NotItemSpecial = noSpecial;
        }
    } restore{originalDirectory, NotItemSpecial};
    std::filesystem::current_path(originalDirectory / "GameServer" / "OpenItem");
    for (std::size_t row = 0; row < std::size(expectedStats); ++row)
    {
        const auto& identity = WikiMeleeWeaponsFixtures::Added[row];
        const auto& stats = expectedStats[row];
        const std::string label = identity.category;
        int index = -1, matches = 0;
        for (int i = 0; i < MAX_ITEM; ++i)
            if (sItem[i].CODE == identity.code) { index = i; ++matches; }
        Require(matches == 1, label + ": missing or duplicate CODE");
        const auto& entry = sItem[index];
        Require(std::strcmp(entry.LastCategory, identity.category) == 0 &&
            std::strcmp(entry.DorpItem, identity.category) == 0 &&
            std::strcmp(entry.ItemNameIndex, stats.name) == 0,
            label + ": content identity differs");
        Require(entry.Class == ITEM_CLASS_WEAPON_TWO && entry.SetModelPosi == INVENTORY_POS_RHAND &&
            entry.WeaponClass == ITEM_WEAPONCLASS_NOT_SHOOTING &&
            entry.w == ITEMSIZE * 2 && entry.h == ITEMSIZE * 4,
            label + ": wiki handedness/grid metadata differs");
        const DWORD family = identity.code & sinITEM_MASK2;
        Require(entry.SoundIndex == (family == sinWA1 ? SIN_SOUND_AXES :
            family == sinWH1 ? SIN_SOUND_HAMMER : SIN_SOUND_SWORDS), label + ": wrong weapon sound");

        auto definition = std::make_unique<sDEF_ITEMINFO>();
        auto path = Priston::Platform::ResolveCaseInsensitivePath(label + ".txt");
        Require(DecodeItemInfo(path.data(), definition.get()) != 0, label + ": definition decode failed");
        const auto& def = *definition;
        Require(def.Item.CODE == identity.code && std::strcmp(def.Item.ItemName, stats.name) == 0,
            label + ": parsed identity/English name differs");
        for (int field = 0; field < 4; ++field)
            Require(def.sDamage[field] == stats.damage[field], label + ": damage endpoint differs");
        Require(def.sAttack_Rating[0] == stats.rating[0] && def.sAttack_Rating[1] == stats.rating[1] &&
            def.Item.Critical_Hit == stats.critical && def.Item.Attack_Speed == 8 &&
            def.Item.Shooting_Range == 0 && Near(def.fBlock_Rating[0], static_cast<float>(stats.block)) &&
            Near(def.fBlock_Rating[1], static_cast<float>(stats.block)), label + ": attack properties differ");
        Require(def.Item.Level == stats.level && def.Item.Strength == stats.strength &&
            def.Item.Spirit == stats.spirit && def.Item.Talent == stats.talent &&
            def.Item.Dexterity == 0 && def.Item.Health == 0, label + ": base requirements differ");
        Require(def.Item.JobItem.Lev_Damage[0] == 0 && def.Item.JobItem.Lev_Damage[1] == stats.damageDivisor &&
            def.Lev_Attack_Rating[0] == 1 && def.Lev_Attack_Rating[1] == 3 &&
            def.Item.JobItem.Add_Critical_Hit == stats.specialCritical &&
            def.Item.JobItem.Add_Attack_Speed == stats.specialSpeed,
            label + ": specialization definition differs");
        Require(def.Item.Price > 0 && def.Item.Weight > 0 && def.sDurability[0] > 0,
            label + ": economic or durability fields missing");
        if (identity.code == (sinWA1 | sin32))
            Require(def.Item.Price == 2650000 && def.Item.Weight == 122 &&
                def.sDurability[0] == 280 && def.sDurability[1] == 300,
                label + ": approved WA131 provisional values differ");
        if (identity.code == (sinWH1 | sin33))
            Require(def.Item.Price == 2000000 && def.Item.Weight == 130 &&
                def.sDurability[0] == 230 && def.sDurability[1] == 240,
                label + ": approved WH132 provisional values differ");

        for (int roll = 0; roll < 192; ++roll)
        {
            // Exercise 64 plain, 64 Mechanician and 64 primary-family rolls.
            // NotItemSpecial uses the production suppression path and also
            // clears fixed primary specializations on swords and axes.
            const int mode = roll % 3;
            const bool specialized = mode != 0;
            const int familyJob = family == sinWS2 ? JOBCODE_KNIGHT : JOBCODE_FIGHTER;
            const DWORD familyMask = family == sinWS2 ? JOB_CODE_KNIGHT : JOB_CODE_FIGHTER;
            const int job = mode == 1 ? JOBCODE_MECHANICIAN : mode == 2 ? familyJob : 0;
            const DWORD jobMask = mode == 1 ? JOB_CODE_MECHANICIAN : mode == 2 ? familyMask : 0;
            NotItemSpecial = specialized ? 0 : 1;
            sITEMINFO generated{};
            Require(CreateDefItem(&generated, definition.get(), job) != 0,
                label + ": item generation failed");
            Require(generated.CODE == identity.code &&
                Within(generated.Damage[0], stats.damage[0], stats.damage[1]) &&
                Within(generated.Damage[1], stats.damage[2], stats.damage[3]) &&
                Within(generated.Attack_Rating, stats.rating[0], stats.rating[1]) &&
                generated.Attack_Speed == 8 && generated.Critical_Hit == stats.critical &&
                Near(generated.fBlock_Rating, static_cast<float>(stats.block)),
                label + ": generated combat stat outside wiki range");
            Require(generated.JobCodeMask == jobMask && generated.JobItem.Lev_Damage[0] == 0 &&
                generated.JobItem.Lev_Damage[1] == (specialized ? stats.damageDivisor : 0) &&
                Within(generated.JobItem.Lev_Attack_Rating, specialized ? 1 : 0, specialized ? 3 : 0) &&
                generated.JobItem.Add_Critical_Hit == (specialized ? stats.specialCritical : 0) &&
                generated.JobItem.Add_Attack_Speed == (specialized ? stats.specialSpeed : 0),
                label + ": generated specialization differs");
            Require(generated.Price == def.Item.Price + (specialized ? def.Item.Price * 2 / 10 : 0) &&
                generated.Weight == def.Item.Weight, label + ": generated economics differ");
            if (!specialized)
            {
                const sITEM_SPECIAL emptySpecialization{};
                Require(std::memcmp(&generated.JobItem, &emptySpecialization, sizeof(emptySpecialization)) == 0 &&
                    generated.Strength == stats.strength && generated.Spirit == stats.spirit &&
                    generated.Talent == stats.talent && generated.Level == stats.level,
                    label + ": plain item retained specialization or changed requirements");
            }
            Require(generated.fIncrease_Life == 0 && generated.fIncrease_Mana == 0 &&
                generated.fIncrease_Stamina == 0 && generated.fLife_Regen == 0 &&
                generated.fMana_Regen == 0 && generated.fStamina_Regen == 0,
                label + ": conditional set bonus leaked into base stats");
#ifdef _W_SERVER
            Require(CheckItemForm(&generated) != 0, label + ": generated server authentication invalid");
#endif
        }
    }
    std::cout << "21 melee wiki definitions, handedness and 4032 plain/specialized generations passed.\n";
    return 0;
}
