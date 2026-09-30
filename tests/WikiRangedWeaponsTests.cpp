#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "game/items/ItemTable.h"
#include "WikiRangedWeaponsFixtures.h"

#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
struct Range { int low, high; };
struct Expected
{
    int damage[4];
    Range attack, defence;
    int level, strength, talent, dexterity, critical, range, specialCritical, specialRange;
    int weight, price;
    Range durability;
};
// Standard cards: Arcos, Lan%C3%A7as and Garras on wiki.priston.com.br.
// Hand icons were checked per card: bows two-handed; javelins and claws one-handed.
// Economic fields are retained from dormant definitions, including unspecified durability.
constexpr Expected expected[] = {
    {{86,90,109,112},{170,192},{0,0},115,82,85,202,20,255,5,25,75,1850000,{173,187}},
    {{96,100,119,122},{182,202},{0,0},118,82,85,202,20,255,5,25,78,2800000,{136,155}},
    {{107,110,129,132},{192,214},{0,0},123,82,90,209,20,255,5,25,83,3100000,{136,155}},
    {{122,125,144,147},{207,229},{0,0},130,82,90,216,20,255,5,25,88,3300000,{136,155}},
    {{137,140,159,162},{222,244},{0,0},140,82,90,223,20,255,5,25,88,3300000,{136,155}},
    {{165,168,187,190},{236,258},{0,0},165,84,100,230,21,260,6,30,85,2200000,{210,225}},
    {{200,203,223,226},{251,273},{0,0},172,84,105,237,21,260,6,30,72,4600000,{170,190}},
    {{87,91,107,110},{178,198},{0,0},115,82,95,169,17,255,6,25,43,1750000,{0,0}},
    {{97,101,117,120},{186,206},{0,0},118,82,95,169,17,255,6,25,48,2700000,{136,155}},
    {{108,111,127,130},{192,212},{0,0},123,82,100,176,17,255,6,25,53,3000000,{136,155}},
    {{120,123,139,142},{202,222},{0,0},130,82,100,183,17,255,6,25,58,3200000,{136,155}},
    {{132,135,151,154},{212,232},{0,0},140,82,100,190,17,255,6,25,58,3200000,{136,155}},
    {{156,159,175,178},{222,242},{0,0},165,84,110,197,18,260,7,30,58,2080000,{0,0}},
    {{189,192,209,212},{232,252},{0,0},172,84,115,204,18,260,7,30,58,2080000,{0,0}},
    {{93,96,110,113},{201,220},{98,103},115,180,100,80,19,0,4,0,73,1850000,{166,190}},
    {{105,108,121,124},{209,228},{98,103},118,179,95,80,19,0,4,0,86,2800000,{120,140}},
    {{115,118,131,134},{221,240},{114,119},123,186,100,80,19,0,4,0,92,2800000,{120,140}},
    {{127,130,143,146},{233,252},{122,127},130,193,100,80,19,0,4,0,98,3300000,{120,140}},
    {{139,142,154,158},{245,264},{130,135},140,200,100,80,19,0,4,0,98,3300000,{120,140}},
    {{163,166,178,182},{257,276},{138,143},165,207,110,80,20,0,5,0,85,2350000,{204,228}},
    {{196,199,213,216},{269,288},{146,151},172,214,115,80,20,0,5,0,85,2350000,{204,228}}
};
static_assert(std::size(expected) == WikiRangedWeaponsFixtures::Added.size());
void Require(bool valid, const std::string& message)
{
    if (!valid) throw std::runtime_error(message);
}
template<class T> bool Equal(const T* actual, Range range)
{
    return actual[0] == range.low && actual[1] == range.high;
}
bool Within(int actual, Range range) { return actual >= range.low && actual <= range.high; }
}

int RunWikiRangedWeaponsTests()
{
    Require(Priston::Items::InitializeItemTable(), "Catalogue initialization failed");
    const auto original = std::filesystem::current_path();
    struct Restore
    {
        std::filesystem::path path;
        int noSpecial;
        ~Restore() { std::error_code ec; std::filesystem::current_path(path, ec); NotItemSpecial = noSpecial; }
    } restore{original, NotItemSpecial};
    std::filesystem::current_path(original / "GameServer" / "OpenItem");
    for (std::size_t n = 0; n < std::size(expected); ++n)
    {
        const auto& identity = WikiRangedWeaponsFixtures::Added[n];
        const auto& e = expected[n];
        const std::string label = identity.category;
        const DWORD family = identity.code & sinITEM_MASK2;
        const bool bow = family == sinWS1, claw = family == sinWC1;
        const int job = bow ? JOBCODE_ARCHER : claw ? JOBCODE_MECHANICIAN : JOBCODE_ATALANTA;
        const DWORD jobMask = bow ? JOB_CODE_ARCHER : claw ? JOB_CODE_MECHANICIAN : JOB_CODE_ATALANTA;
        const int damageDivisor = family == sinWT1 ? 6 : 7;
        auto def = std::make_unique<sDEF_ITEMINFO>();
        std::string file = Priston::Platform::ResolveCaseInsensitivePath(label + ".txt");
        Require(DecodeItemInfo(file.data(), def.get()) != 0, label + ": decode failed");
        int index = -1, matches = 0;
        for (int i = 0; i < MAX_ITEM; ++i)
            if (sItem[i].CODE == identity.code) { index = i; ++matches; }
        Require(matches == 1 && def->Item.CODE == identity.code, label + ": missing/colliding identity");
        const auto& catalog = sItem[index];
        Require(std::strcmp(catalog.LastCategory, identity.category) == 0 &&
            std::strcmp(catalog.ItemNameIndex, def->Item.ItemName) == 0 &&
            std::strcmp(catalog.DorpItem, identity.category) == 0, label + ": identity/name/drop identifier differs");
        Require(catalog.Class == (bow ? ITEM_CLASS_WEAPON_TWO : ITEM_CLASS_WEAPON_ONE) &&
            catalog.SetModelPosi == (bow ? INVENTORY_POS_LHAND : INVENTORY_POS_RHAND) &&
            catalog.WeaponClass == (claw ? ITEM_WEAPONCLASS_NOT_SHOOTING : ITEM_WEAPONCLASS_SHOOTING) &&
            catalog.w == ITEMSIZE * (family == sinWT1 ? 1 : 2) && catalog.h == ITEMSIZE * (claw ? 3 : 4),
            label + ": handedness/attachment/inventory metadata differs");
        Require(def->Item.Level == e.level && def->Item.Strength == e.strength && def->Item.Talent == e.talent &&
            def->Item.Dexterity == e.dexterity && def->Item.Spirit == 0 && def->Item.Health == 0,
            label + ": requirements differ");
        for (int part = 0; part < 4; ++part)
            Require(def->sDamage[part] == e.damage[part], label + ": four-value damage tuple differs");
        Require(Equal(def->sAttack_Rating, e.attack) && Equal(def->sDefence, e.defence) &&
            def->Item.Attack_Speed == 8 && def->Item.Shooting_Range == e.range && def->Item.Critical_Hit == e.critical,
            label + ": attack/defence/base scalar differs");
        Require(Equal(def->sDurability, e.durability) && def->Item.Weight == e.weight && def->Item.Price == e.price,
            label + ": retained/provisional economics differ");
        Require(Equal(def->Lev_Attack_Rating, family == sinWT1 ? Range{0,0} : Range{1,3}) &&
            def->Item.JobItem.Lev_Damage[0] == 0 && def->Item.JobItem.Lev_Damage[1] == damageDivisor &&
            def->Item.JobItem.Add_Critical_Hit == e.specialCritical && def->Item.JobItem.Add_Attack_Speed == 1 &&
            def->Item.JobItem.Add_Shooting_Range == e.specialRange, label + ": specialization differs");
        auto lower = std::make_unique<sDEF_ITEMINFO>(*def);
        Require(SetLowerItem(lower.get()) != 0 && lower->Item.Damage[0] == e.damage[0] &&
            lower->Item.Damage[1] == e.damage[2], label + ": minimum damage tuple differs");
        for (int roll = 0; roll < 128; ++roll)
        {
            sITEMINFO item{};
            const bool specialized = roll % 2 != 0;
            NotItemSpecial = specialized ? 0 : 1;
            Require(CreateDefItem(&item, def.get(), specialized ? job : 0) != 0, label + ": generation failed");
            Require(item.CODE == identity.code && item.Level == e.level &&
                Within(item.Damage[0], {e.damage[0], e.damage[1]}) &&
                Within(item.Damage[1], {e.damage[2], e.damage[3]}) && Within(item.Attack_Rating, e.attack) &&
                Within(item.Defence, e.defence) && item.Critical_Hit == e.critical &&
                item.Attack_Speed == 8 && item.Shooting_Range == e.range,
                label + ": generated combat stats differ");
            Require(item.Weight == e.weight && item.Price == e.price + (specialized ? e.price / 5 : 0) &&
                Within(item.Durability[1], e.durability) && item.Durability[0] <= item.Durability[1],
                label + ": generated economic/durability fields differ");
            if (!specialized)
                Require(item.Strength == e.strength && item.Talent == e.talent && item.Dexterity == e.dexterity,
                    label + ": plain generation changed requirements");
            Require(item.JobCodeMask == (specialized ? jobMask : 0) && item.JobItem.Lev_Damage[0] == 0 &&
                item.JobItem.Lev_Damage[1] == (specialized ? damageDivisor : 0) &&
                item.JobItem.Add_Critical_Hit == (specialized ? e.specialCritical : 0) &&
                item.JobItem.Add_Attack_Speed == (specialized ? 1 : 0) &&
                item.JobItem.Add_Shooting_Range == (specialized ? e.specialRange : 0) &&
                Within(item.JobItem.Lev_Attack_Rating, specialized && family != sinWT1 ? Range{1,3} : Range{0,0}),
                label + ": generated specialization differs");
            Require(item.fIncrease_Life == 0 && item.fIncrease_Mana == 0 && item.fIncrease_Stamina == 0 &&
                item.fLife_Regen == 0 && item.fMana_Regen == 0 && item.fStamina_Regen == 0 &&
                item.fBlock_Rating == 0 && item.fAbsorb == 0 && item.fSpeed == 0,
                label + ": absent wiki combat stat or conditional set bonus leaked into item");
            for (short resistance : item.Resistance)
                Require(resistance == 0, label + ": unexpected resistance");
#ifdef _W_SERVER
            Require(CheckItemForm(&item) != 0, label + ": generated server integrity stamp is invalid");
#endif
        }
    }
    std::cout << "21 wiki bow, javelin and claw definitions and 2688 item generations passed.\n";
    return 0;
}
