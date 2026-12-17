#include "app/sinLinkHeader.h"
#include "game/skills/SkillPlays.h"
#include "presentation/ui/drawing/drawsub.h"

#include <algorithm>
#include <array>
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

// The info boxes' corners, whole edges and centre cover exactly the tiles drawn one by one before, with their
// materials, for every size; a box narrower than two tiles keeps the tile-by-tile draws in their order.
void RequireBoxTiles()
{
    const int materials[9] = {10, 11, 12, 13, 14, 15, 16, 17, 18};
    std::vector<TexBoxQuad> quads;
    const auto tiles = [](int tilesX, int tilesY) {
        std::vector<std::array<int, 3>> drawn;
        for (int i = 0; i < tilesX; i++)
            for (int j = 0; j < tilesY; j++)
            {
                const int x = 100 + i * 16, y = 50 + j * 16;
                if (i == 0 && j == 0) drawn.push_back({10, x, y});
                if (j == 0 && i != 0 && i + 1 < tilesX) drawn.push_back({11, x, y});
                if (j == 0 && i + 1 == tilesX) drawn.push_back({12, x, y});
                if (i == 0 && j != 0 && j + 1 != tilesY) drawn.push_back({13, x, y});
                if (i != 0 && j != 0 && i + 1 != tilesX && j + 1 != tilesY) drawn.push_back({14, x, y});
                if (i + 1 == tilesX && j != 0 && j + 1 != tilesY) drawn.push_back({15, x, y});
                if (i == 0 && j + 1 == tilesY) drawn.push_back({16, x, y});
                if (i != 0 && j + 1 == tilesY && i + 1 != tilesX) drawn.push_back({17, x, y});
                if (j + 1 == tilesY && i + 1 == tilesX) drawn.push_back({18, x, y});
            }
        return drawn;
    };
    for (int tilesX = 0; tilesX <= 6; ++tilesX)
        for (int tilesY = 0; tilesY <= 6; ++tilesY)
        {
            TexBoxQuads(materials, 100, 50, tilesX, tilesY, quads);
            std::vector<std::array<int, 3>> covered;
            for (const TexBoxQuad &quad : quads)
            {
                if (quad.w != 16 * quad.repeatU || quad.h != 16 * quad.repeatV)
                    throw std::runtime_error("a box quad does not repeat whole tiles");
                for (int u = 0; u < quad.repeatU; ++u)
                    for (int v = 0; v < quad.repeatV; ++v)
                        covered.push_back({quad.material, quad.x + 16 * u, quad.y + 16 * v});
            }
            auto expected = tiles(tilesX, tilesY);
            if (tilesX >= 2 && tilesY >= 2)
            {
                std::sort(covered.begin(), covered.end());
                std::sort(expected.begin(), expected.end());
                if (quads.size() > 9)
                    throw std::runtime_error("a box drew more than its corners, edges and centre");
            }
            if (covered != expected)
                throw std::runtime_error("a box's quads cover other tiles than its tile-by-tile draws");
        }
    TexBoxQuads(materials, 0, 0, 10, 15, quads);
    if (quads.size() != 9)
        throw std::runtime_error("a 10 by 15 box is not nine quads");
}

int RunSkillInfoTests(const char *dumpPath)
{
    RequireServerSlots();
    RequireBoxTiles();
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
