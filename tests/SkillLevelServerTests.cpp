#include "SkillServerFixtures.h"

#include "game/skills/SkillPlays.h"

#include <iostream>

int rsRecvProcessSkill( rsPLAYINFO *lpPlayInfo , smTRANS_COMMAND *lpTransCommand );

using namespace SkillServerFixtures;

namespace
{
void Learn(rsPLAYINFO& player, DWORD code, int point)
{
    player.bSkillPoint[FindClassSkillSlot(code) - 1] = static_cast<BYTE>(point);
}

// The slot of a skill is its place in its class's skill window, as the save keeps it.
void TestSlots()
{
    Require(FindClassSkillSlot(SKILL_EXTREME_SHIELD) == 1 && FindClassSkillSlot(SKILL_POISON_ATTRIBUTE) == 3 &&
        FindClassSkillSlot(SKILL_PHYSICAL_ABSORB) == 4 && FindClassSkillSlot(SKILL_HYPER_SONIC) == 18 &&
        FindClassSkillSlot(SKILL_HOLY_BENEDIC) == 20, "a skill sits in the wrong slot");
}

// A cast's level is the client's, no higher than the player learned; an unlearned skill casts at level 0, which every
// receiver refuses.
void TestLearnedLevels()
{
    auto mechanician = Player(JOBCODE_MECHANICIAN, 120);
    Learn(*mechanician, SKILL_HYPER_SONIC, 3);
    const DWORD sent = SKILL_PLAY_HYPER_SONIC | (10 << 8) | (2 << 12);
    Require(rsLearnedSkillCode(mechanician.get(), sent) == (SKILL_PLAY_HYPER_SONIC | (3 << 8) | (2 << 12)),
        "a cast above the learned level kept its level");
    Require(rsLearnedSkillCode(mechanician.get(), SKILL_PLAY_HYPER_SONIC | (2 << 8)) == (SKILL_PLAY_HYPER_SONIC | (2 << 8)),
        "a cast below the learned level changed");
    Learn(*mechanician, SKILL_HYPER_SONIC, 0);
    Require(rsLearnedSkillCode(mechanician.get(), sent) == (SKILL_PLAY_HYPER_SONIC | (2 << 12)),
        "an unlearned skill kept a level");

    // Triple Impact's second strike plays Impact: the higher of the two skills' levels bounds it.
    auto fighter = Player(JOBCODE_FIGHTER, 120);
    Learn(*fighter, SKILL_IMPACT, 2);
    Learn(*fighter, SKILL_TRIPLE_IMPACT, 7);
    Require(((rsLearnedSkillCode(fighter.get(), SKILL_PLAY_IMPACT | (7 << 8)) >> 8) & 0xF) == 7 &&
        ((rsLearnedSkillCode(fighter.get(), SKILL_PLAY_IMPACT | (9 << 8)) >> 8) & 0xF) == 7,
        "Impact's play is not bounded by the higher of Impact and Triple Impact");

    // Another class's play byte, and Mourning of Pray which members repeat with the caster's level, keep theirs.
    auto knight = Player(JOBCODE_KNIGHT, 120);
    ZeroMemory(knight->bSkillPoint, sizeof(knight->bSkillPoint));
    Require(rsLearnedSkillCode(knight.get(), SKILL_PLAY_HYPER_SONIC | (10 << 8)) == (SKILL_PLAY_HYPER_SONIC | (10 << 8)),
        "another class's play was bounded by the knight's skills");
    auto shaman = Player(JOBCODE_SHAMAN, 120);
    Learn(*shaman, SKILL_MOURNING_OF_PRAY, 1);
    Require(rsLearnedSkillCode(shaman.get(), SKILL_PLAY_MOURNING_OF_PRAY | (10 << 8)) ==
        (SKILL_PLAY_MOURNING_OF_PRAY | (10 << 8)), "Mourning of Pray's echo lost the caster's level");
}

// A buff from the process-skill packet takes the learned level's values.
void TestProcessSkill()
{
    auto priestess = Player(JOBCODE_PRIESTESS, 120);
    Learn(*priestess, SKILL_HOLY_REFLECTION, 2);
    smTRANS_COMMAND command{};
    command.size = sizeof(smTRANS_COMMAND);
    command.WParam = SKILL_PLAY_HOLY_REFLECTION | (10 << 8);
    rsRecvProcessSkill(priestess.get(), &command);
    Require(priestess->dwSkill_HolyReflection_Param ==
        static_cast<DWORD>(SkillLevels<SKILL_HOLY_REFLECTION, SkillColumn::ReturnDamage>()[1]),
        "Holy Reflection took the client's level over the learned one");
}
}

int RunSkillLevelServerTests()
{
    dwPlayServTime = 100000;
    TestSlots();
    TestLearnedLevels();
    TestProcessSkill();
    std::cout << "Skill casts take no level above the learned one on the server.\n";
    return 0;
}
