#include "app/sinLinkHeader.h"
#include "game/skills/SkillPlays.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

extern char szSkillInfoBuff2[5000];
extern int MonsterDamageLine;
extern int ChainDamageLine;
extern int SkillUseWeaponClass;

namespace
{
// Every skill's tooltip at every point and in both layouts: its text, its line
// bookkeeping and its box height. Pinned so that rewrites of ShowSkillInfo
// keep the text byte for byte.
constexpr std::uint64_t kExpectedSkillInfoHash = 0xe42e549a2ee49c78ull;

struct Digest
{
    std::uint64_t value = 1469598103934665603ull;
    void Add(const void *data, std::size_t size)
    {
        const auto *bytes = static_cast<const unsigned char *>(data);
        for(std::size_t i = 0; i < size; ++i)
            value = (value ^ bytes[i]) * 1099511628211ull;
    }
    void Add(int number) { Add(&number, sizeof(number)); }
    void Add(const char *text) { Add(text, std::strlen(text) + 1); }
};

std::uint64_t ShowEverySkill(std::FILE *dump)
{
    // Some lines add the character's strength.
    static smCHAR_INFO character{};
    character.Strength = 85;
    smCHAR_INFO *const previous = sinChar;
    sinChar = &character;
    Digest digest;
    for(int index = 0; index < SIN_MAX_SKILL; ++index)
    {
        if(!sSkill[index].CODE)
            continue;
        for(int point = 0; point <= SKILL_POINT_MAX; ++point)
            for(int icon = 0; icon < 2; ++icon)
            {
                sSKILL skill = sSkill[index];
                // The game copies the matching description when it learns a skill.
                const sSKILL_INFO *info = nullptr;
                for(const sSKILL_INFO &candidate : sSkill_Info)
                    if(candidate.CODE == skill.CODE)
                        info = &candidate;
                if(!info)
                    continue;
                std::memcpy(&skill.Skill_Info, info, sizeof(sSKILL_INFO));
                skill.Point = point;
                sSKILLBOX box{};
                box.BoxRect = {300, 300, 340, 340};
                MonsterDamageLine = ChainDamageLine = 0;
                ShowSkillUpInfo = 0;
                cSkill.ShowSkillInfo(&skill, &box, icon);
                digest.Add(static_cast<int>(skill.CODE));
                digest.Add(point);
                digest.Add(icon);
                digest.Add(szSkillInfoBuff);
                digest.Add(szSkillInfoBuff2);
                for(const int count : SkillDocLineCnt)
                    digest.Add(count);
                for(const int iconIndex : SkillIconIndex)
                    digest.Add(iconIndex);
                digest.Add(SkillInconCnt);
                digest.Add(NextSkillLevelLine);
                digest.Add(SkillUseWeaponClass);
                digest.Add(MonsterDamageLine);
                digest.Add(ChainDamageLine);
                digest.Add(static_cast<int>(SkillBoxSize.y));
                if(dump)
                    std::fprintf(dump, "== %08X point %d icon %d lines %d next %d monster %d chain %d\n%s\n--\n%s\n",
                        static_cast<unsigned>(skill.CODE), point, icon, static_cast<int>(SkillBoxSize.y),
                        NextSkillLevelLine, MonsterDamageLine, ChainDamageLine, szSkillInfoBuff, szSkillInfoBuff2);
            }
    }
    sinChar = previous;
    return digest.value;
}

// The server bounds a cast's level by the learned level of the slot FindClassSkillSlot names: the slot the skill
// window gives the skill, for every class and slot; every skill with a play byte has one.
void RequireServerSlots()
{
    for (const int job : {JOBCODE_FIGHTER, JOBCODE_MECHANICIAN, JOBCODE_ARCHER, JOBCODE_PIKEMAN, JOBCODE_ATALANTA,
             JOBCODE_KNIGHT, JOBCODE_MAGICIAN, JOBCODE_PRIESTESS, JOBCODE_ASSASSIN, JOBCODE_SHAMAN, JOBCODE_MARTIALARTIST})
        for (int slot = 1; slot <= SKILL_SLOT_COUNT; ++slot)
        {
            const sSKILL *skill = FindClassSlotSkill(job, slot);
            if (!skill || FindClassSkillSlot(skill->CODE) != slot)
                throw std::runtime_error("job " + std::to_string(job) + " slot " + std::to_string(slot) +
                    " holds a skill whose code names another slot");
        }
    for (const SkillPlay &row : SkillPlays)
        if (!FindSkillInfo(row.Code) || FindClassSkillSlot(row.Code) < 1 || FindClassSkillSlot(row.Code) > SKILL_SLOT_COUNT)
            throw std::runtime_error("a play byte names no skill of a slot: " + std::to_string(row.Code));
}
}

int RunSkillInfoTests(const char *dumpPath)
{
    RequireServerSlots();
    std::FILE *dump = dumpPath ? std::fopen(dumpPath, "wb") : nullptr;
    const std::uint64_t hash = ShowEverySkill(dump);
    if(dump)
        std::fclose(dump);
    if(dumpPath)
        return 0;
    if(hash != kExpectedSkillInfoHash)
    {
        std::cerr << "Skill tooltips changed: hash 0x" << std::hex << hash << '\n';
        return 1;
    }
    std::cout << "Skill tooltips of every skill, point and layout are unchanged.\n";
    return 0;
}
