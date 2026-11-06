// Evaluates characters with the game's own rules for tools/balance: the stat pipeline (cINVENTORY::SetItemToChar),
// the item definitions and rolls of GameServer/OpenItem, the hit, block and critical chances and the damage rules.
// Runs in the server directory; reads one request a line from standard input and answers each with one JSON line.
//
//   player <job> <level> <tier> <shop|perfect> <reserve> <strength spirit talent dexterity health weights> <family>...
//     Builds the class at the level: the starting stats, the level's points (every level quest done) spent first on
//     the requirements of the best item of each family (in the order given), as long as reserve percent of the
//     level's points stays for the weights, and then by the weights. Families are
//     catalogue prefixes (wa1, ds1, da1|da3 for either, or1 or1 for two rings); an item is the family's highest level
//     the character may wear,
//     made as the NPC shop sells it (shop) or perfect with the class's spec when it takes one (perfect).
//   allow <code>...
//     Limits the items the next players wear to these codes (a character's obtainable items); none lifts the limit.
//   versus <level> <life> <attack min> <attack max> <defence> <absorption> <accuracy>
//     The last player's normal attacks against a monster with these stats, and the monster's against the player.

#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/combat/CombatRules.h"
#include "game/items/ItemTable.h"
#include "game/quests/EliteQuest.h"
#include "game/world/playsub.h"
#include "game/world/field.h"
#include "network/dispatch/netplay.h"
#include "Server/onserver.h"
#include "Server/svr_Damage.h"
#include "persistence/characters/record.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
constexpr DWORD EVERY_LEVEL_QUEST = QUESTBIT_LEVEL_30 | QUESTBIT_LEVEL_55 | QUESTBIT_LEVEL_70 | QUESTBIT_LEVEL_80 |
    QUESTBIT_LEVEL_85 | QUESTBIT_LEVEL_90 | QUESTBIT_LEVEL_80_2 | QUESTBIT_LEVEL_90_2 |
    Priston::EliteQuest::STATE_POINT_QUEST_BIT;
constexpr int STAT_COUNT = 5;

struct Definition
{
    std::unique_ptr<sDEF_ITEMINFO> item;
    const sITEM *catalogue;
    std::string code;
};

std::vector<Definition> LoadDefinitions()
{
    std::vector<Definition> definitions;
    for (const auto &file : std::filesystem::directory_iterator("GameServer/OpenItem"))
    {
        if (!file.is_regular_file() || lstrcmpi(file.path().extension().string().c_str(), ".txt"))
            continue;
        auto definition = std::make_unique<sDEF_ITEMINFO>();
        std::string path = file.path().string();
        if (!DecodeItemInfo(path.data(), definition.get()) || !definition->Item.CODE || definition->Item.UniqueItem)
            continue;
        const sITEM *catalogue = nullptr;
        for (int index = 0; index < MAX_ITEM && !catalogue; ++index)
            if (sItem[index].CODE == definition->Item.CODE)
                catalogue = &sItem[index];
        if (!catalogue)
            continue;
        std::string code = catalogue->LastCategory;
        std::transform(code.begin(), code.end(), code.begin(), [](unsigned char c) { return std::tolower(c); });
        definitions.push_back({std::move(definition), catalogue, code});
    }
    return definitions;
}

int *StatOf(smCHAR_INFO &info, int stat)
{
    int *stats[STAT_COUNT] = {&info.Strength, &info.Spirit, &info.Talent, &info.Dexterity, &info.Health};
    return stats[stat];
}

int Requirement(const sITEMINFO &item, int stat)
{
    const int requirements[STAT_COUNT] = {item.Strength, item.Spirit, item.Talent, item.Dexterity, item.Health};
    return requirements[stat];
}

// The inventory slot (sInven index) the item goes to, the second ring to the free ring slot.
int SlotOf(DWORD itemClass, const bool taken[INVENTORY_MAX_POS])
{
    switch (itemClass)
    {
    case ITEM_CLASS_WEAPON_ONE:
    case ITEM_CLASS_WEAPON_TWO: return 0;
    case ITEM_CLASS_SHIELDS: return 1;
    case ITEM_CLASS_ARMOR: return 2;
    case ITEM_CLASS_AMULET: return 3;
    case ITEM_CLASS_RING: return taken[4] ? 5 : 4;
    case ITEM_CLASS_SHELTOM: return 6;
    case ITEM_CLASS_ARMLET: return 7;
    case ITEM_CLASS_GLOVES: return 8;
    case ITEM_CLASS_BOOTS: return 9;
    default: return -1;
    }
}

sITEMINFO MakeItem(const sDEF_ITEMINFO &definition, int job, bool perfect)
{
    sITEMINFO item{};
    sDEF_ITEMINFO copy = definition;
    if (perfect)
    {
        if (!CreatePerfectItem(&item, &copy, job))
            CreatePerfectItem(&item, &copy, 0);
        return item;
    }
    SetLowerItem(&copy);
    item = copy.Item;
    ReformItem(&item);
    return item;
}

struct Player
{
    int job = 0;
    std::vector<std::string> items;
    std::vector<std::string> unworn;
    bool shield = false;
    DWORD weapon = 0;
};

class Model
{
public:
    // The stat pipeline works on the client's own character (lpCurPlayer), which the server role has none of.
    Model() : definitions(LoadDefinitions()), actor(std::make_unique<smCHAR>())
    {
        lpCurPlayer = actor.get();
    }

    std::string Build(std::istringstream &request)
    {
        int job = 0;
        int level = 0;
        int tier = 0;
        int reserve = 0;
        std::string variant;
        int weights[STAT_COUNT] = {};
        request >> job >> level >> tier >> variant >> reserve;
        for (int &weight : weights)
            request >> weight;
        const int *start = FindNewCharacterInit(job);
        if (!request || !start || level < 1 || level > CHAR_LEVEL_MAX || (variant != "shop" && variant != "perfect"))
            return Error("bad player request");
        const bool perfect = variant == "perfect";
        player.job = job;

        smCHAR_INFO &info = lpCurPlayer->smCharInfo;
        info = smCHAR_INFO{};
        sinChar = &info;
        info.JOB_CODE = player.job;
        info.Level = level;
        info.ChangeJob = tier;
        for (int stat = 0; stat < STAT_COUNT; ++stat)
            *StatOf(info, stat) = start[stat + 1];
        int points = (level - 1) * 5 + GetStatePoint_LevelQuest(level, EVERY_LEVEL_QUEST);
        const int kept = points * std::clamp(reserve, 0, 100) / 100;
        sinQuest_levelLog = EVERY_LEVEL_QUEST;
        cInvenTory.SearchJobAndSetting();

        for (auto &slot : cInvenTory.InvenItem)
            slot = sITEM{};
        for (auto &slot : sInven)
            slot.ItemIndex = 0;
        bool taken[INVENTORY_MAX_POS] = {};
        bool twoHanded = false;
        player.items.clear();
        player.unworn.clear();
        player.shield = false;
        player.weapon = 0;

        std::string family;
        int worn = 0;
        while (request >> family)
        {
            std::vector<std::string> prefixes;
            std::istringstream alternatives(family);
            for (std::string prefix; std::getline(alternatives, prefix, '|');)
                prefixes.push_back(prefix);
            std::vector<const Definition *> candidates;
            for (const auto &definition : definitions)
                for (const std::string &prefix : prefixes)
                    if (definition.code.compare(0, prefix.size(), prefix) == 0 && definition.item->Item.Level <= level &&
                        (allowed.empty() || allowed.count(definition.code)))
                        candidates.push_back(&definition);
            // The highest level first; among items of one level the dearest (then the first code), except the starting
            // items of level 0, where the first code is the plain one.
            std::sort(candidates.begin(), candidates.end(), [](const Definition *a, const Definition *b) {
                if (a->item->Item.Level != b->item->Item.Level)
                    return a->item->Item.Level > b->item->Item.Level;
                if (a->item->Item.Level != 0 && a->item->Item.Price != b->item->Item.Price)
                    return a->item->Item.Price > b->item->Item.Price;
                return a->code < b->code;
            });
            bool equipped = false;
            for (const Definition *candidate : candidates)
            {
                const DWORD itemClass = candidate->catalogue->Class;
                if (twoHanded && itemClass == ITEM_CLASS_SHIELDS)
                    break;
                const int slot = SlotOf(itemClass, taken);
                if (slot < 0 || taken[slot])
                    break;
                if (itemClass == ITEM_CLASS_WEAPON_TWO && taken[1])
                    continue;
                sITEM item = *candidate->catalogue;
                item.sItemInfo = MakeItem(*candidate->item, player.job, perfect);
                item.NotUseFlag = 0;
                cInvenTory.CharOnlySetItem(&item);
                if (item.sItemInfo.NotUseFlag || item.NotUseFlag)
                    continue;
                int needed[STAT_COUNT] = {};
                int total = 0;
                for (int stat = 0; stat < STAT_COUNT; ++stat)
                {
                    needed[stat] = std::max(0, Requirement(item.sItemInfo, stat) - *StatOf(info, stat));
                    total += needed[stat];
                }
                if (total > points - kept)
                    continue;
                for (int stat = 0; stat < STAT_COUNT; ++stat)
                    *StatOf(info, stat) += needed[stat];
                points -= total;
                item.Flag = 1;
                item.ItemPosition = slot + 1;
                cInvenTory.InvenItem[worn] = item;
                sInven[slot].ItemIndex = worn + 1;
                ++worn;
                taken[slot] = true;
                twoHanded = twoHanded || itemClass == ITEM_CLASS_WEAPON_TWO;
                player.shield = player.shield || (item.sItemInfo.CODE & sinITEM_MASK2) == sinDS1;
                if (slot == 0)
                    player.weapon = item.sItemInfo.CODE;
                player.items.push_back(candidate->code);
                equipped = true;
                break;
            }
            if (!equipped)
                player.unworn.push_back(family);
        }

        int weightTotal = 0;
        for (int weight : weights)
            weightTotal += std::max(0, weight);
        if (weightTotal > 0)
        {
            int given = 0;
            int heaviest = 0;
            for (int stat = 0; stat < STAT_COUNT; ++stat)
            {
                const int share = points * std::max(0, weights[stat]) / weightTotal;
                *StatOf(info, stat) += share;
                given += share;
                if (weights[stat] > weights[heaviest])
                    heaviest = stat;
            }
            *StatOf(info, heaviest) += points - given;
        }
        else
            info.StatePoint = points;

        ReformCharForm();
        cInvenTory.SetItemToChar();
        info.Life[0] = info.Life[1];
        return Describe(info);
    }

    std::string Allow(std::istringstream &request)
    {
        allowed.clear();
        for (std::string code; request >> code;)
        {
            std::transform(code.begin(), code.end(), code.begin(), [](unsigned char c) { return std::tolower(c); });
            allowed.insert(code);
        }
        return "{\"allowed\":" + std::to_string(allowed.size()) + "}";
    }

    std::string Versus(std::istringstream &request)
    {
        int level = 0;
        int life = 0;
        int attack[2] = {};
        int defence = 0;
        int absorption = 0;
        int accuracy = 0;
        request >> level >> life >> attack[0] >> attack[1] >> defence >> absorption >> accuracy;
        if (!request || !player.job || life <= 0 || attack[0] > attack[1])
            return Error("bad versus request");
        const smCHAR_INFO &info = lpCurPlayer->smCharInfo;
        sinChar = &lpCurPlayer->smCharInfo;
        if (info.Attack_Damage[0] > info.Attack_Damage[1])
            return Error("the player's damage range is reversed");

        auto playInfo = std::make_unique<rsPLAYINFO>();
        auto monster = std::make_unique<smCHAR>();
        playInfo->smCharInfo = info;
        monster->smCharInfo.Level = level;
        // The server rolls a critical only for the chance the client sends.
        const int sent = Priston::Combat::WeaponCanCritical(player.weapon) ? info.Critical_Hit : 0;
        const int critical = sent ? std::clamp(GetCritical(playInfo.get(), monster.get(), sent), 0, 100) : 0;

        // The client rolls rand()%100 against the chance and hits on an equal roll.
        const double hit = RollChance(sinGetAccuracy(level, defence));
        double damage = 0;
        for (int power = info.Attack_Damage[0]; power <= info.Attack_Damage[1]; ++power)
        {
            const double normal = Landed(Priston::Combat::AbsorbPercent(power, absorption), life, level, info.Level);
            const double hard = Landed(Priston::Combat::AbsorbPercent(Priston::Combat::CriticalPower(power), absorption),
                life, level, info.Level);
            damage += normal + (hard - normal) * critical / 100.0;
        }
        damage /= info.Attack_Damage[1] - info.Attack_Damage[0] + 1;

        const double monsterHit = RollChance(sinGetMonsterAccuracy(level, accuracy));
        int block = info.Chance_Block ? sinGetBlockRating(level) : 0;
        if (player.shield)
            block = std::min(block, Priston::Combat::SHIELD_BLOCK_MOST);
        const double blocked = std::clamp(block, 0, 100) / 100.0;
        double taken = 0;
        for (int power = attack[0]; power <= attack[1]; ++power)
            taken += Priston::Combat::AbsorbFlat(power, info.Absorption);
        taken /= attack[1] - attack[0] + 1;

        std::ostringstream out;
        out << "{\"hit\":" << hit << ",\"critical\":" << critical << ",\"damage\":" << damage
            << ",\"monster_hit\":" << monsterHit << ",\"block\":" << blocked << ",\"monster_damage\":" << taken << "}";
        return out.str();
    }

private:
    static double RollChance(int chance)
    {
        return std::clamp(chance + 1, 0, 100) / 100.0;
    }

    // The damage a hit deals after the server's cut of a hit on a stronger monster.
    static double Landed(int damage, int life, int targetLevel, int attackerLevel)
    {
        if (!Priston::Combat::HitIsCut(damage, life, targetLevel, attackerLevel))
            return damage;
        return (Priston::Combat::CutHitLeast(life) + Priston::Combat::CutHitMost(life)) / 2.0;
    }

    static std::string Error(const char *message)
    {
        return std::string("{\"error\":\"") + message + "\"}";
    }

    static void List(std::ostringstream &out, const char *name, const std::vector<std::string> &values)
    {
        out << ",\"" << name << "\":[";
        for (size_t index = 0; index < values.size(); ++index)
            out << (index ? "," : "") << '"' << values[index] << '"';
        out << ']';
    }

    std::string Describe(const smCHAR_INFO &info) const
    {
        std::ostringstream out;
        out << "{\"job\":" << info.JOB_CODE << ",\"level\":" << info.Level << ",\"stats\":[" << info.Strength << ','
            << info.Spirit << ',' << info.Talent << ',' << info.Dexterity << ',' << info.Health << ']';
        List(out, "items", player.items);
        List(out, "unworn", player.unworn);
        out << ",\"attack_rating\":" << info.Attack_Rating << ",\"damage\":[" << info.Attack_Damage[0] << ','
            << info.Attack_Damage[1] << "],\"attack_speed\":" << info.Attack_Speed << ",\"critical\":"
            << info.Critical_Hit << ",\"defence\":" << info.Defence << ",\"block\":" << info.Chance_Block
            << ",\"absorption\":" << info.Absorption << ",\"life\":" << info.Life[1] << ",\"mana\":" << info.Mana[1]
            << ",\"stamina\":" << info.Stamina[1] << ",\"life_regen\":" << info.Life_Regen << ",\"mana_regen\":"
            << info.Mana_Regen << ",\"move_speed\":" << info.Move_Speed << '}';
        return out.str();
    }

    std::vector<Definition> definitions;
    std::unique_ptr<smCHAR> actor;
    std::set<std::string> allowed;
    Player player;
};
} // namespace

int main()
{
    if (!Priston::Items::InitializeItemTable())
        return 1;
    Model model;
    std::string line;
    while (std::getline(std::cin, line))
    {
        std::istringstream request(line);
        std::string command;
        request >> command;
        if (command == "player")
            std::cout << model.Build(request) << '\n';
        else if (command == "allow")
            std::cout << model.Allow(request) << '\n';
        else if (command == "versus")
            std::cout << model.Versus(request) << '\n';
        else if (!command.empty())
            std::cout << "{\"error\":\"unknown command\"}\n";
        std::cout.flush();
    }
    return 0;
}
