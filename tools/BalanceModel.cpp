// Evaluates characters with the game's own rules for tools/balance: the stat pipeline (cINVENTORY::SetItemToChar),
// the item definitions and rolls of GameServer/OpenItem, the hit, block and critical chances and the damage rules.
// Runs in the server directory; reads one request a line from standard input and answers each with one JSON line.
//
//   player <job> <level> <tier> <shop|roll|perfect> <reserve> <strength spirit talent dexterity health weights> <family>...
//     Builds the class at the level: the starting stats, the level's points (every level quest done) spent first on
//     the requirements of the best item of each family (in the order given), as long as reserve percent of the
//     level's points stays for the weights, and then by the weights. Families are
//     catalogue prefixes (wa1, ds1, da1|da3 for either, or1 or1 for two rings); an item is the family's highest level
//     the character may wear,
//     made as the NPC shop sells it (shop), as a monster drops it (roll) or perfect with the class's spec (perfect).
//     A trailing "train <slot>..." gives the class's skills their points in that order (see Train).
//   skills <job>
//     The class's skill slots: name, the level that opens it, whether it plays an attack or a buff.
//   allow <code>...
//     Limits the items the next players wear to these codes (a character's obtainable items); none lifts the limit.
//   versus <level> <life> <attack min> <attack max> <defence> <absorption> <accuracy> <skill rate> <skill min>
//          <skill max> [<slot> <option>...]
//     The last player's normal attacks against a monster with these stats, and the monster's against the player (its
//     skill attacks, a skill rate percent of its attacks, always hit); with a slot, also one cast of that trained
//     skill as the options say the client sends it (see SkillHit).

#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "core/GameMath.h"
#include "core/Random.h"
#include "game/combat/CombatRules.h"
#include "game/combat/damage.h"
#include "game/items/ItemTable.h"
#include "game/quests/EliteQuest.h"
#include "game/skills/SkillPlays.h"
#include "game/skills/SkillSlots.h"
#include "game/skills/SkillTable.h"
#include "game/skills/tempskron/fighter/FighterSkills.h"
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
#include <utility>
#include <vector>

namespace
{
constexpr DWORD EVERY_LEVEL_QUEST = QUESTBIT_LEVEL_30 | QUESTBIT_LEVEL_55 | QUESTBIT_LEVEL_70 | QUESTBIT_LEVEL_80 |
    QUESTBIT_LEVEL_85 | QUESTBIT_LEVEL_90 | QUESTBIT_LEVEL_80_2 | QUESTBIT_LEVEL_90_2 |
    Priston::EliteQuest::STATE_POINT_QUEST_BIT;
constexpr int STAT_COUNT = 5;
constexpr DWORD MONSTER_SERIAL = 1;
constexpr unsigned SKILL_SEED = 1;
constexpr int SKILL_SAMPLES = 400;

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

enum class Variant
{
    Shop,
    Roll,
    Perfect,
};

// The item as the NPC shop sells it, as a monster drops it (CreateDefItem's rolls with both generators seeded by the
// item's code, so the same for every request of the item), or perfect with the class's spec when it takes one.
sITEMINFO MakeItem(const sDEF_ITEMINFO &definition, int job, Variant variant)
{
    sITEMINFO item{};
    sDEF_ITEMINFO copy = definition;
    if (variant == Variant::Perfect)
    {
        if (!CreatePerfectItem(&item, &copy, job))
            CreatePerfectItem(&item, &copy, 0);
        return item;
    }
    if (variant == Variant::Roll)
    {
        srand(definition.Item.CODE);
        Priston::Random::Seed(definition.Item.CODE);
        CreateDefItem(&item, &copy, 0);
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
    int points[SIN_MAX_USE_SKILL] = {};
};

// The play byte a skill's attack sends: its first row in SkillPlays, 0 for a passive.
DWORD PlayOf(DWORD skillCode)
{
    for (const SkillPlay &row : SkillPlays)
        if (row.Code == skillCode)
            return row.Play;
    return 0;
}

// The AttackState values whose area hits deal damage in RecvRangeAttack: plain (0), knock-back (1), slow (3), Shield
// Strike (5), and fire, lightning, holy, ice, enchanted lightning and poison (100, 101, 103-106).
bool AreaStateDamages(int state)
{
    return state == 0 || state == 1 || state == 3 || state == 5 || state == 100 || state == 101 ||
        (state >= 103 && state <= 106);
}

std::string Quoted(const char *text)
{
    std::string quoted = "\"";
    for (const char *c = text; *c; ++c)
        if (*c != '"' && *c != '\\' && static_cast<unsigned char>(*c) >= 0x20)
            quoted += *c;
    return quoted + '"';
}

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
        player.job = 0;
        std::fill(std::begin(player.points), std::end(player.points), 0);
        for (auto &skill : sinSkill.UseSkill)
            skill = sSKILL{};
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
        const std::pair<const char *, Variant> variants[] = {
            {"shop", Variant::Shop}, {"roll", Variant::Roll}, {"perfect", Variant::Perfect}};
        const auto made = std::find_if(std::begin(variants), std::end(variants),
            [&](const auto &named) { return variant == named.first; });
        if (!request || !start || level < 1 || level > CHAR_LEVEL_MAX || made == std::end(variants))
            return Error("bad player request");
        const Variant itemVariant = made->second;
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

        std::vector<int> training;
        std::string family;
        int worn = 0;
        while (request >> family)
        {
            if (family == "train")
            {
                for (int slot; request >> slot;)
                    training.push_back(slot);
                if (!request.eof())
                    return Error("bad train slots");
                break;
            }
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
                item.sItemInfo = MakeItem(*candidate->item, player.job, itemVariant);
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

        Train(info, training);
        ReformCharForm();
        cInvenTory.SetItemToChar();
        info.Life[0] = info.Life[1];
        return Describe(info);
    }

    std::string Skills(std::istringstream &request)
    {
        int job = 0;
        request >> job;
        if (!request || !FindClassSkillSet(job))
            return Error("bad skills request");
        std::ostringstream out;
        out << "{\"skills\":[";
        bool first = true;
        for (int slot = 1; slot <= SKILL_SLOT_COUNT; ++slot)
        {
            const sSKILL *skill = FindClassSlotSkill(job, slot);
            const sSKILL_INFO *info = skill ? FindSkillInfo(skill->CODE) : nullptr;
            if (!info)
                continue;
            out << (first ? "" : ",") << "{\"slot\":" << slot << ",\"name\":" << Quoted(info->SkillName)
                << ",\"level\":" << info->RequireLevel << ",\"plays\":" << (PlayOf(skill->CODE) ? "true" : "false") << '}';
            first = false;
        }
        out << "]}";
        return out.str();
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
        int skillRate = 0;
        int skillAttack[2] = {};
        request >> level >> life >> attack[0] >> attack[1] >> defence >> absorption >> accuracy >> skillRate >>
            skillAttack[0] >> skillAttack[1];
        if (!request || !player.job || life <= 0 || attack[0] > attack[1] || skillRate < 0 || skillRate > 100 ||
            skillAttack[0] > skillAttack[1])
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
            damage += HitDamage(power, critical, absorption, life, level, info.Level);
        damage /= info.Attack_Damage[1] - info.Attack_Damage[0] + 1;

        std::string skill;
        int slot = 0;
        if (request >> slot)
        {
            std::string failure;
            skill = SkillHit(info, slot, request, level, life, absorption, failure);
            if (!failure.empty())
                return Error(failure.c_str());
        }

        const double monsterHit = RollChance(sinGetMonsterAccuracy(level, accuracy));
        int block = info.Chance_Block ? sinGetBlockRating(level) : 0;
        if (player.shield)
            block = std::min(block, Priston::Combat::SHIELD_BLOCK_MOST);
        const double blocked = std::clamp(block, 0, 100) / 100.0;
        double taken = 0;
        for (int power = attack[0]; power <= attack[1]; ++power)
            taken += Priston::Combat::AbsorbFlat(power, info.Absorption);
        taken /= attack[1] - attack[0] + 1;
        double skillTaken = 0;
        for (int power = skillAttack[0]; power <= skillAttack[1]; ++power)
            skillTaken += Priston::Combat::AbsorbFlat(power, info.Absorption);
        skillTaken /= skillAttack[1] - skillAttack[0] + 1;

        std::ostringstream out;
        out << "{\"hit\":" << hit << ",\"critical\":" << critical << ",\"damage\":" << damage
            << ",\"monster_hit\":" << monsterHit << ",\"block\":" << blocked << ",\"monster_damage\":" << taken
            << ",\"monster_skill_rate\":" << skillRate / 100.0 << ",\"monster_skill_damage\":" << skillTaken;
        if (!skill.empty())
            out << ",\"skill\":" << skill;
        out << '}';
        return out.str();
    }

private:
    // The points of each trained slot, in the order given: as many as the level allows (SkillPointRequiredLevel), up to
    // SKILL_POINT_MAX, from the slot's pool with every quest done, in the slots the tier opens. The tier's skills go
    // into sinSkill as a loaded record puts them, so SetItemToChar applies the passives.
    // A skill slot opens only once the slot before it has a point (cSKILL::CheckingNowSkillState), so a trained slot
    // first gives one point to every slot before it that has none.
    void Train(const smCHAR_INFO &info, const std::vector<int> &training)
    {
        int pools[2] = {NormalSkillPointTotal(info.Level, EVERY_LEVEL_QUEST),
            EliteSkillPointTotal(info.Level, Priston::EliteQuest::QUEST_LOG_MASK)};
        const int open = std::min(SkillSlotsForChangeJob(info.ChangeJob), SIN_MAX_USE_SKILL);
        // Gives the slot points up to most, as the level and the slot's pool allow; false when it gets none.
        const auto learn = [&](int slot, int most) {
            const sSKILL *skill = FindClassSlotSkill(info.JOB_CODE, slot);
            const sSKILL_INFO *skillInfo = skill ? FindSkillInfo(skill->CODE) : nullptr;
            if (!skillInfo)
                return false;
            int &pool = pools[IsEliteSkillSlot(slot) ? 1 : 0];
            int &points = player.points[slot];
            while (points < most && pool > 0 && SkillPointRequiredLevel(skillInfo->RequireLevel, points) <= info.Level)
            {
                ++points;
                --pool;
            }
            return points > 0;
        };
        for (int slot : training)
        {
            if (slot < 1 || slot >= open)
                continue;
            // The slots before it take their point only when the slot itself can be reached.
            int kept[SIN_MAX_USE_SKILL];
            std::copy(std::begin(player.points), std::end(player.points), std::begin(kept));
            const int keptPools[2] = {pools[0], pools[1]};
            bool reached = true;
            for (int before = 1; before < slot && reached; ++before)
                reached = player.points[before] > 0 || learn(before, 1);
            if (reached && learn(slot, SKILL_POINT_MAX))
                continue;
            std::copy(std::begin(kept), std::end(kept), std::begin(player.points));
            pools[0] = keptPools[0];
            pools[1] = keptPools[1];
        }
        for (int slot = 1; slot < open; ++slot)
        {
            const sSKILL *skill = FindClassSlotSkill(info.JOB_CODE, slot);
            const sSKILL_INFO *skillInfo = skill ? FindSkillInfo(skill->CODE) : nullptr;
            if (!skillInfo)
                continue;
            sSKILL &used = sinSkill.UseSkill[slot];
            used = *skill;
            used.Skill_Info = *skillInfo;
            used.Skill_Info.SkillNum = slot - 1;
            used.Flag = 1;
            used.Point = player.points[slot];
        }
    }

    // One cast of the trained skill on the monster, through the server's own skill rules. The words after the slot
    // say how the client sends the skill (its event code holds no table of it):
    //   power2=weapon|weapon_min|damage|points  the packet's Power2: the weapon's damage (both or the least), the
    //                                         character's damage, or the skill's points (default 0);
    //   main=1      an area skill names the clicked monster as its main target (the client passes it);
    //   param=<column>  the client rolls the packet's parameter (SkillCode bits 12-15) between half the skill's column
    //               value plus one and that value (Multi Spark's sparks);
    //   hits=<column>|<count>  the packets one cast sends (Raving's Speed, Triple Impact's Hit).
    // An area skill goes through rsSetSkillRangeAttack: a main target takes the main power (with the server's cut)
    // and, while it stays on the target list, the area power too; any other monster the area power. A single-target
    // skill goes through rsSetSkillAttack and the critical roll. Averaged over SKILL_SAMPLES casts, both generators
    // (rand and Priston::Random) seeded, so a request always answers the same. life_cost is the life a landed packet
    // costs the character (Raving's).
    std::string SkillHit(const smCHAR_INFO &info, int slot, std::istringstream &request, int level, int life,
        int absorption, std::string &failure)
    {
        const sSKILL *skill = slot >= 1 && slot < SIN_MAX_USE_SKILL ? FindClassSlotSkill(info.JOB_CODE, slot) : nullptr;
        const sSKILL_INFO *skillInfo = skill ? FindSkillInfo(skill->CODE) : nullptr;
        const int points = skillInfo ? player.points[slot] : 0;
        const DWORD play = skillInfo ? PlayOf(skill->CODE) : 0;
        if (!points || !play)
        {
            failure = "the skill is not trained or attacks with no play";
            return {};
        }

        short weapon[2] = {};
        if (sInven[0].ItemIndex)
            for (int index = 0; index < 2; ++index)
                weapon[index] = cInvenTory.InvenItem[sInven[0].ItemIndex - 1].sItemInfo.Damage[index];
        short power2[2] = {};
        bool main = false;
        int param = 0;
        int hits = 1;
        for (std::string word; request >> word;)
        {
            const size_t equals = word.find('=');
            const std::string key = word.substr(0, equals);
            const std::string value = equals == std::string::npos ? std::string() : word.substr(equals + 1);
            if (key == "power2" && value == "weapon")
                std::copy(std::begin(weapon), std::end(weapon), std::begin(power2));
            else if (key == "power2" && value == "weapon_min")
                power2[0] = weapon[0];
            else if (key == "power2" && value == "damage")
                for (int index = 0; index < 2; ++index)
                    power2[index] = SaturateShort(info.Attack_Damage[index]);
            else if (key == "power2" && value == "points")
                power2[0] = static_cast<short>(points);
            else if (key == "main")
                main = value == "1";
            else if (key == "param" && SkillColumnValue(skill->CODE, value, points))
                param = SkillColumnValue(skill->CODE, value, points);
            else if (key == "hits" && !value.empty() && std::isdigit(static_cast<unsigned char>(value[0])))
                hits = std::stoi(value);
            else if (key == "hits" && SkillColumnValue(skill->CODE, value, points))
                hits = SkillColumnValue(skill->CODE, value, points);
            else
            {
                failure = "bad cast option " + word;
                return {};
            }
        }

        auto playInfo = std::make_unique<rsPLAYINFO>();
        ZeroMemory(playInfo.get(), sizeof(rsPLAYINFO));
        playInfo->smCharInfo = info;
        for (int index = 0; index < 2; ++index)
            playInfo->sLimitDamage[index] = SaturateShort(info.Attack_Damage[index]);
        for (int learned = 1; learned <= SKILL_SLOT_COUNT; ++learned)
            playInfo->bSkillPoint[learned - 1] = static_cast<BYTE>(player.points[learned]);
        if (!rsCheckSkillLevel(playInfo.get(), play))
        {
            failure = "the skill's tier is above the level";
            return {};
        }
        auto monster = std::make_unique<smCHAR>();
        monster->dwObjectSerial = MONSTER_SERIAL;
        monster->smCharInfo.State = smCHAR_STATE_ENEMY;
        monster->smCharInfo.Level = level;
        monster->smCharInfo.Life[0] = monster->smCharInfo.Life[1] = life;
        monster->smCharInfo.Absorption = absorption;
        const int sent = Priston::Combat::WeaponCanCritical(player.weapon) ? info.Critical_Hit : 0;

        srand(SKILL_SEED);
        Priston::Random::Seed(SKILL_SEED);
        bool area = false;
        double clicked = 0;
        double others = 0;
        for (int sample = 0; sample < SKILL_SAMPLES; ++sample)
        {
            const int rolled = param ? GetRandomPos(param / 2 + 1, param) : 0;
            TRANS_ATTACKDATA attack{};
            TRANS_SKIL_ATTACKDATA hit{};
            TRANS_SKIL_ATTACKDATA2 range{};
            range.SkillCode = static_cast<int>(play | (points << 8) | (rolled << 12));
            for (int index = 0; index < 2; ++index)
            {
                range.Power[index] = SaturateShort(info.Attack_Damage[index]);
                range.Power2[index] = power2[index];
            }
            range.Critical[0] = static_cast<short>(info.Critical_Hit);
            range.Critical[1] = static_cast<short>(ClassAttackStat(info));
            range.dwMainTargetObject = main ? MONSTER_SERIAL : 0;
            hit.TargetCount = 1;
            hit.dwTarObjectSerial[0] = MONSTER_SERIAL;
            hit.Power = -1;
            if (rsSetSkillRangeAttack(playInfo.get(), monster.get(), &attack, &hit, &range) && hit.Power >= 0)
            {
                if (!AreaStateDamages(hit.AttackState))
                {
                    failure = "the area skill deals no damage";
                    return {};
                }
                area = true;
                const double spread = Priston::Combat::AbsorbPercent(hit.Power, absorption);
                const DWORD *listed = hit.dwTarObjectSerial;
                const DWORD *listEnd = listed + hit.TargetCount;
                const bool stillListed = std::find(listed, listEnd, MONSTER_SERIAL) != listEnd;
                const double struck = main
                    ? Landed(Priston::Combat::AbsorbPercent(attack.Power, absorption), life, level, info.Level) : 0.0;
                clicked += struck + (stillListed ? spread : 0.0);
                others += spread;
                continue;
            }
            TRANS_ATTACKDATA2 packet{};
            packet.SkillCode = range.SkillCode;
            for (int index = 0; index < 2; ++index)
            {
                packet.Power[index] = range.Power[index];
                packet.Power2[index] = range.Power2[index];
            }
            packet.Critical[0] = static_cast<short>(sent);
            packet.Critical[1] = range.Critical[1];
            packet.dwTarObjectSerial = MONSTER_SERIAL;
            attack = TRANS_ATTACKDATA{};
            attack.Power = GetRandomPos(info.Attack_Damage[0], info.Attack_Damage[1]);
            if (!rsSetSkillAttack(playInfo.get(), monster.get(), &attack, &packet))
            {
                failure = "the skill deals no damage";
                return {};
            }
            const int critical = packet.Critical[0]
                ? std::clamp(GetCritical(playInfo.get(), monster.get(), packet.Critical[0]), 0, 100) : 0;
            clicked += HitDamage(attack.Power, critical, absorption, life, level, info.Level);
        }
        if (!area)
            others = clicked;
        const SkillLevelInts *mana = FindSkillLevels(skill->CODE, SkillColumn::UseMana);
        const int lifeCost = skill->CODE == SKILL_RAVING ? RavingLifeCost(points, info.Life[1]) : 0;
        std::ostringstream out;
        out << "{\"name\":" << Quoted(skillInfo->SkillName) << ",\"points\":" << points << ",\"area\":"
            << (area ? "true" : "false") << ",\"hits\":" << hits << ",\"damage\":" << clicked / SKILL_SAMPLES
            << ",\"area_damage\":" << others / SKILL_SAMPLES << ",\"mana\":" << (mana ? (*mana)[points - 1] : 0)
            << ",\"life_cost\":" << lifeCost << '}';
        return out.str();
    }

    // A skill table value at the skill's points, by the column's name; 0 for a column the model does not read.
    static int SkillColumnValue(DWORD code, const std::string &name, int points)
    {
        const std::pair<const char *, SkillColumn> columns[] = {
            {"Speed", SkillColumn::Speed}, {"Hit", SkillColumn::Hit}, {"Num", SkillColumn::Num}};
        for (const auto &column : columns)
            if (name == column.first)
                if (const SkillLevelInts *values = FindSkillLevels(code, column.second))
                    return (*values)[points - 1];
        return 0;
    }

    // A landed normal-power hit after the critical chance, the monster's absorption and the cut hit.
    static double HitDamage(int power, int critical, int absorption, int life, int level, int attackerLevel)
    {
        const double normal = Landed(Priston::Combat::AbsorbPercent(power, absorption), life, level, attackerLevel);
        const double hard = Landed(Priston::Combat::AbsorbPercent(Priston::Combat::CriticalPower(power), absorption),
            life, level, attackerLevel);
        return normal + (hard - normal) * critical / 100.0;
    }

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

    // Over an hour, so the whole points the steps gain lose almost nothing to their last fraction.
    static double RegenPerSecond(float increase)
    {
        constexpr int seconds = 3600;
        float carry = 0;
        int gained = 0;
        for (int step = 0; step < seconds * REGEN_FRAMES_PER_SECOND / REGEN_FRAMES_PER_STEP; ++step)
            gained += RegenStep(carry, increase);
        return gained / static_cast<double>(seconds);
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
        out << ",\"points\":[";
        for (int slot = 1; slot < SIN_MAX_USE_SKILL; ++slot)
            out << (slot > 1 ? "," : "") << player.points[slot];
        out << ']';
        out << ",\"attack_rating\":" << info.Attack_Rating << ",\"damage\":[" << info.Attack_Damage[0] << ','
            << info.Attack_Damage[1] << "],\"attack_speed\":" << info.Attack_Speed << ",\"critical\":"
            << info.Critical_Hit << ",\"defence\":" << info.Defence << ",\"block\":" << info.Chance_Block
            << ",\"absorption\":" << info.Absorption << ",\"life\":" << info.Life[1] << ",\"mana\":" << info.Mana[1]
            << ",\"stamina\":" << info.Stamina[1] << ",\"life_regen\":" << info.Life_Regen << ",\"mana_regen\":"
            << info.Mana_Regen << ",\"life_per_second\":" << RegenPerSecond(NaturalLifeRegen(info))
            << ",\"mana_per_second\":" << RegenPerSecond(NaturalManaRegen(info)) << ",\"move_speed\":" << info.Move_Speed
            << '}';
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
        else if (command == "skills")
            std::cout << model.Skills(request) << '\n';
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
