#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "game/items/ItemTable.h"
#include "WikiAccessoriesFixtures.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
struct Range { float low = 0, high = 0; };
struct Expected
{
    int level = 0, spirit = 0, strength = 0, dexterity = 0, capacity = 0;
    Range defence, attack, absorb, life, mana, stamina;
    Range lifeRegen, manaRegen, staminaRegen, specialLife, specialMana, specialAbsorb;
    int weight = 0, price = 0;
    Range durability;
};
Expected Amulet(int level, int spirit, Range life, Range mana, Range specialMana, int price)
{
    Expected e;
    e.level = level; e.spirit = spirit; e.life = life; e.mana = mana;
    e.specialMana = specialMana; e.weight = 5; e.price = price;
    return e;
}
Expected Bracelet(int level, int strength, int dexterity, int capacity, Range defence,
    Range attack, int weight, int price, Range durability)
{
    Expected e;
    e.level = level; e.strength = strength; e.dexterity = dexterity; e.capacity = capacity;
    e.defence = defence; e.attack = attack; e.weight = weight; e.price = price;
    e.durability = durability;
    return e;
}
Expected Ring(int level, int spirit, Range life, Range stamina, float specialLife, int price)
{
    Expected e;
    e.level = level; e.spirit = spirit; e.life = life; e.stamina = stamina;
    e.specialLife = {specialLife, specialLife}; e.weight = 5; e.price = price;
    return e;
}
Expected Sheltom(int level, int spirit, Range lifeRegen, Range manaRegen,
    float specialLife, Range specialMana, int price)
{
    Expected e;
    e.level = level; e.spirit = spirit; e.lifeRegen = lifeRegen; e.manaRegen = manaRegen;
    e.specialLife = {specialLife, specialLife}; e.specialMana = specialMana;
    e.weight = 2; e.price = price;
    return e;
}
std::array<Expected, 24> Expectations()
{
    std::array<Expected, 24> e{{
        Amulet(95, 85, {26,34}, {44,50}, {.6f,.9f}, 80000),
        Amulet(100, 90, {29,37}, {49,55}, {.7f,1}, 100000),
        Amulet(105, 95, {32,40}, {54,60}, {.8f,1.1f}, 120000),
        Amulet(110, 95, {35,43}, {59,65}, {.9f,1.2f}, 140000),
        Amulet(130, 85, {75,75}, {75,75}, {3.6f,3.8f}, 140000),
        Amulet(100, 80, {65,65}, {65,65}, {2.6f,2.8f}, 150000),
        Bracelet(108,90,88,95,{146,160},{150,160},63,1000000,{123,135}),
        Bracelet(118,95,90,100,{156,170},{160,170},68,1200000,{123,135}),
        Bracelet(123,95,92,100,{222,236},{170,180},73,1400000,{123,135}),
        Bracelet(130,95,92,100,{291,305},{180,190},78,1600000,{123,135}),
        Bracelet(140,95,92,100,{360,374},{190,200},78,1600000,{123,135}),
        Bracelet(165,100,94,115,{429,443},{200,210},57,960000,{190,200}),
        Bracelet(172,105,96,120,{498,512},{220,230},59,1020000,{200,210}),
        Bracelet(172,105,105,200,{567,581},{320,330},59,1020000,{200,210}),
        {},
        Ring(95,85,{23,26},{58,75},.6f,80000),
        Ring(100,90,{26,29},{63,80},.7f,100000),
        Ring(105,95,{29,32},{68,85},.8f,120000),
        Ring(110,95,{32,35},{73,90},.9f,140000),
        Ring(115,95,{35,38},{78,95},.9f,140000),
        Ring(100,80,{55,55},{40,40},2.4f,150000),
        Sheltom(105,160,{2.6f,2.8f},{2.3f,2.6f},1.3f,{1.7f,2},576000),
        Sheltom(110,170,{2.9f,3.1f},{2.5f,2.8f},1.5f,{1.8f,2.1f},640000),
        Sheltom(115,180,{3.2f,3.4f},{2.7f,3},1.7f,{1.9f,2.2f},704000)
    }};
    e[4].lifeRegen = {5.4f,5.9f}; e[4].manaRegen = {4.6f,5.5f};
    e[4].staminaRegen = {4.6f,5.8f}; e[4].stamina = {65,65}; e[4].specialLife = {3.6f,3.8f};
    e[5].lifeRegen = {4.4f,4.9f}; e[5].manaRegen = {3.6f,4.5f};
    e[5].staminaRegen = {3.6f,4.8f}; e[5].stamina = {55,55}; e[5].specialLife = {2.6f,2.8f};
    e[13].absorb = {15.1f,15.4f};
    e[13].lifeRegen = e[13].manaRegen = e[13].staminaRegen = {4,4};
    e[14].level = 108; e[14].spirit = 174; e[14].defence = {166,180};
    e[14].absorb = {7.9f,8.3f}; e[14].mana = {74,90};
    e[14].specialAbsorb = {1.2f,1.8f}; e[14].specialMana = {1.4f,1.9f};
    e[14].weight = 59; e[14].price = 760000; e[14].durability = {114,134};
    e[19].lifeRegen = {1.3f,1.8f}; e[19].manaRegen = {.4f,1.1f}; e[19].staminaRegen = {.8f,1.3f};
    e[20].weight = 3; e[20].defence = {42,49}; e[20].attack = {52,66};
    e[20].absorb = {2.6f,3.9f}; e[20].mana = {55,55};
    e[20].lifeRegen = {3.1f,3.6f}; e[20].manaRegen = {2.6f,3.3f}; e[20].staminaRegen = {2.3f,2.8f};
    return e;
}
void Require(bool valid, const std::string& message)
{
    if (!valid) throw std::runtime_error(message);
}
void CheckValue(float value, Range expected, const std::string& field)
{
    Require(value >= expected.low - .001f && value <= expected.high + .001f,
        field + " generated value out of wiki range: " + std::to_string(value));
}
template<class T>
void CheckRange(const T* actual, Range expected, const std::string& field, bool decimal = false)
{
    Require(std::abs(static_cast<float>(actual[0]) - expected.low) < .001f, field + " minimum differs");
    // Existing definitions use max + .099 to retain the upper tenth in the legacy float roller.
    const float high = static_cast<float>(actual[1] == 0 ? actual[0] : actual[1]);
    Require(high >= expected.high - .001f && high <= expected.high + (decimal ? .100f : .001f),
        field + " maximum differs");
}
}

int RunWikiAccessoriesTests()
{
    Require(Priston::Items::InitializeItemTable(), "Catalogue initialization failed");
    const auto original = std::filesystem::current_path();
    struct Restore
    {
        std::filesystem::path path;
        int noSpecial;
        ~Restore() { std::error_code ec; std::filesystem::current_path(path, ec); NotItemSpecial = noSpecial; }
    } restore{original, NotItemSpecial};
    // The common gameplay test host runs from tests/assets_test/Client; no render assets are accessed.
    std::filesystem::current_path(original.parent_path() / "Server" / "GameServer" / "OpenItem");
    const auto expected = Expectations();
    for (std::size_t n = 0; n < expected.size(); ++n)
    {
        const auto& identity = WikiAccessoriesFixtures::Added[n];
        const auto& e = expected[n];
        const std::string label = identity.category;
        auto def = std::make_unique<sDEF_ITEMINFO>();
        std::string file = Priston::Platform::ResolveCaseInsensitivePath(label + ".txt");
        Require(DecodeItemInfo(file.data(), def.get()) != 0, label + " decode failed");
        int matches = 0, index = -1;
        for (int i = 0; i < MAX_ITEM; ++i)
            if (sItem[i].CODE == identity.code) { ++matches; index = i; }
        Require(matches == 1 && def->Item.CODE == identity.code, label + " identity mismatch/collision");
        Require(std::strcmp(sItem[index].LastCategory, identity.category) == 0 &&
            std::strcmp(sItem[index].ItemNameIndex, def->Item.ItemName) == 0, label + " English name mismatch");
        Require(def->Item.Level == e.level && def->Item.Spirit == e.spirit && def->Item.Strength == e.strength &&
            def->Item.Dexterity == e.dexterity && def->Item.Potion_Space == e.capacity, label + " requirements/capacity differ");
        Require(def->Item.Weight == e.weight && def->Item.Price == e.price, label + " existing/provisional economics differ");
        CheckRange(def->sDurability, e.durability, label + " durability");
        CheckRange(def->sDefence, e.defence, label + " defence");
        CheckRange(def->sAttack_Rating, e.attack, label + " attack");
        CheckRange(def->fAbsorb, e.absorb, label + " absorb", true);
        CheckRange(def->Increase_Life, e.life, label + " life");
        CheckRange(def->Increase_Mana, e.mana, label + " mana");
        CheckRange(def->Increase_Stamina, e.stamina, label + " stamina");
        CheckRange(def->fLife_Regen, e.lifeRegen, label + " life regeneration", true);
        CheckRange(def->fMana_Regen, e.manaRegen, label + " mana regeneration", true);
        CheckRange(def->fStamina_Regen, e.staminaRegen, label + " stamina regeneration", true);
        CheckRange(def->fSpecial_Mana_Regen, e.specialMana, label + " specialized mana regeneration", true);
        CheckRange(def->fSpecial_Absorb, e.specialAbsorb, label + " specialized absorb", true);
        const bool lifeRange = n == 4 || n == 5;
        CheckRange(def->fSpecial_Life_Regen, lifeRange ? e.specialLife : Range{}, label + " specialized life range");
        if (lifeRange)
        {
            auto lower = std::make_unique<sDEF_ITEMINFO>(*def);
            lower->Item.JobCodeMask = JOB_CODE_MAGICIAN;
            lower->Item.JobItem.Per_Life_Regen = 99;
            Require(SetLowerItem(lower.get()) != 0 &&
                std::abs(lower->Item.JobItem.Per_Life_Regen - e.specialLife.low) < .001f,
                label + " shop minimum specialization differs");
        }
        const bool bracelet = (identity.code & sinITEM_MASK2) == sinOA2;
        CheckRange(def->Lev_Attack_Rating, bracelet ? Range{1,3} : Range{}, label + " per-level attack divisor");
        for (int resistance = 0; resistance < 8; ++resistance)
            CheckRange(def->sResistance[resistance], n == 14 && resistance != 1 && resistance < 6 ? Range{5,9} : Range{},
                label + " resistance " + std::to_string(resistance));
        float firstLifeRoll = -1;
        bool variedLifeRoll = false;
        for (int roll = 0; roll < 128; ++roll)
        {
            sITEMINFO item{};
            const bool specialized = roll % 2 != 0;
            NotItemSpecial = specialized ? 0 : 1;
            Require(CreateDefItem(&item, def.get(), specialized ? JOBCODE_MAGICIAN : 0) != 0, label + " generation failed");
            Require(item.CODE == identity.code && item.Level == e.level, label + " generated identity/level mismatch");
            CheckValue(static_cast<float>(item.Defence), e.defence, label + " defence");
            CheckValue(static_cast<float>(item.Attack_Rating), e.attack, label + " attack");
            CheckValue(item.fAbsorb, e.absorb, label + " absorb");
            CheckValue(item.fIncrease_Life, e.life, label + " life");
            CheckValue(item.fIncrease_Mana, e.mana, label + " mana");
            CheckValue(item.fIncrease_Stamina, e.stamina, label + " stamina");
            CheckValue(item.fLife_Regen, e.lifeRegen, label + " life regeneration");
            CheckValue(item.fMana_Regen, e.manaRegen, label + " mana regeneration");
            CheckValue(item.fStamina_Regen, e.staminaRegen, label + " stamina regeneration");
            Require(item.Critical_Hit == 0 && item.fBlock_Rating == 0 && item.fSpeed == 0,
                label + " conditional set bonus became unconditional");
            Require(item.JobCodeMask == (specialized ? JOB_CODE_MAGICIAN : 0), label + " specialization mask differs");
            CheckValue(item.JobItem.Per_Life_Regen, specialized ? e.specialLife : Range{}, label + " specialized life regeneration");
            if (lifeRange && specialized)
            {
                if (firstLifeRoll < 0) firstLifeRoll = item.JobItem.Per_Life_Regen;
                else variedLifeRoll |= std::abs(firstLifeRoll - item.JobItem.Per_Life_Regen) > .001f;
            }
            CheckValue(item.JobItem.Per_Mana_Regen, specialized ? e.specialMana : Range{}, label + " specialized mana regeneration");
            CheckValue(item.JobItem.Add_fAbsorb, specialized ? e.specialAbsorb : Range{}, label + " specialized absorb");
            CheckValue(static_cast<float>(item.JobItem.Lev_Attack_Rating), specialized && bracelet ? Range{1,3} : Range{}, label + " attack divisor");
            for (int resistance = 0; resistance < 8; ++resistance)
                CheckValue(item.Resistance[resistance], n == 14 && resistance != 1 && resistance < 6 ? Range{5,9} : Range{},
                    label + " generated resistance");
        }
        Require(!lifeRange || variedLifeRoll, label + " specialization HP regeneration did not roll its range");
    }
    std::cout << "24 wiki accessory identities, definitions and 3072 item generations passed.\n";
    return 0;
}
