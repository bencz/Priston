#include "SkillServerFixtures.h"

#include <iostream>

using namespace SkillServerFixtures;

namespace
{
void TestTierLevels()
{
    struct Tier { int play; int level; };
    const Tier tiers[] = {
        {SKILL_PLAY_STINGER, 9}, {SKILL_PLAY_RUNNING_HIT, 9}, {SKILL_PLAY_WISP, 9},
        {SKILL_PLAY_VENOM_TALON, 19}, {SKILL_PLAY_ALAS, 19}, {SKILL_PLAY_SOUL_SHOCK, 19},
        {SKILL_PLAY_SORE_SWORD, 39}, {SKILL_PLAY_BEAT_UP, 39}, {SKILL_PLAY_INPES, 39}, {SKILL_PLAY_BLIND, 39},
        {SKILL_PLAY_FROST_WIND, 59}, {SKILL_PLAY_POLLUTION, 59}, {SKILL_PLAY_PASTING_SHADOW, 59},
    };
    for (const auto& tier : tiers) RequireTier(JOBCODE_ASSASSIN, tier.play, tier.level);
}

void TestSingleTarget()
{
    auto assassin = Player(JOBCODE_ASSASSIN, 80);
    auto fighter = Player(JOBCODE_FIGHTER, 80);
    auto monster = Monster(100);
    monster->smCharInfo.Brood = smCHAR_MONSTER_UNDEAD;

    struct Boost { int play; const int* table; };
    const Boost boosts[] = {
        {SKILL_PLAY_RUNNING_HIT, SkillLevels<SKILL_RUNNING_HIT, SkillColumn::Damage>().data()}, {SKILL_PLAY_VENOM_TALON, SkillLevels<SKILL_VENOM_TALON, SkillColumn::Damage>().data()},
        {SKILL_PLAY_SORE_SWORD, SkillLevels<SKILL_SORE_SWORD, SkillColumn::Damage>().data()}, {SKILL_PLAY_BEAT_UP, SkillLevels<SKILL_BEAT_UP, SkillColumn::Damage>().data()},
        {SKILL_PLAY_FROST_WIND, SkillLevels<SKILL_FROST_WIND, SkillColumn::Damage>().data()}, {SKILL_PLAY_PASTING_SHADOW, SkillLevels<SKILL_PASTING_SHADOW, SkillColumn::Damage>().data()},
    };
    for (const auto& boost : boosts)
        for (int point = 1; point <= 10; ++point)
        {
            SingleHit hit(boost.play, point, 1000);
            Require(rsSetSkillAttack(assassin.get(), monster.get(), &hit.attack, &hit.packet), "Assassin hit refused");
            Require(hit.attack.Power == 1000 + 1000 * boost.table[point - 1] / 100, "Damage boost mismatch");
            Require(hit.attack.AttackState == 1, "A strike changed the attack state");
            SingleHit other(boost.play, point, 1000);
            Require(!rsSetSkillAttack(fighter.get(), monster.get(), &other.attack, &other.packet),
                "Another class used an Assassin skill");
        }

    for (int point = 1; point <= 10; ++point)
    {
        const int low = SkillLevelRanges<SKILL_STINGER, SkillColumn::Damage>()[point - 1][0], high = SkillLevelRanges<SKILL_STINGER, SkillColumn::Damage>()[point - 1][1];
        SingleHit undead(SKILL_PLAY_STINGER, point, 1000);
        Require(rsSetSkillAttack(assassin.get(), monster.get(), &undead.attack, &undead.packet), "Stinger refused");
        Require(undead.attack.Power >= 1000 + low && undead.attack.Power <= 1000 + high, "Stinger damage out of range");
        Require(undead.attack.AttackState == 1, "Stinger forced a critical");

        monster->smCharInfo.Brood = smCHAR_MONSTER_MUTANT;
        SingleHit mutant(SKILL_PLAY_STINGER, point, 1000);
        rsSetSkillAttack(assassin.get(), monster.get(), &mutant.attack, &mutant.packet);
        Require(mutant.attack.Power >= (1000 + low) * 130 / 100 && mutant.attack.Power <= (1000 + high) * 130 / 100,
            "Stinger bonus against mutants missing");
        monster->smCharInfo.Brood = smCHAR_MONSTER_UNDEAD;
    }
}

void TestRange()
{
    auto assassin = Player(JOBCODE_ASSASSIN, 80);
    auto pikeman = Player(JOBCODE_PIKEMAN, 80);
    auto target = Monster(101);
    for (int point = 1; point <= 10; ++point)
    {
        RangeHit shock(SKILL_PLAY_SOUL_SHOCK, point, 3);
        Require(rsSetSkillRangeAttack(assassin.get(), nullptr, &shock.attack, &shock.area, &shock.packet) &&
            shock.area.AttackState == 2 && shock.area.AttackSize == SkillLevels<SKILL_SOUL_SHOCK, SkillColumn::Range>()[point - 1] &&
            shock.area.Power == SkillLevels<SKILL_SOUL_SHOCK, SkillColumn::Time>()[point - 1], "Soul Shock is not a stun area");

        RangeHit wisp(SKILL_PLAY_WISP, point, 3);
        Require(!rsSetSkillRangeAttack(assassin.get(), nullptr, &wisp.attack, &wisp.area, &wisp.packet),
            "Wisp accepted as an area");

        // The aimed target takes the full blow and leaves the splash list; the others take half.
        RangeHit beat(SKILL_PLAY_BEAT_UP, point, 3);
        Require(rsSetSkillRangeAttack(assassin.get(), target.get(), &beat.attack, &beat.area, &beat.packet) &&
            beat.area.AttackState == 0 && beat.area.AttackSize == Beat_Up_Range, "Beat Up shock wave refused");
        const int full = 100 + 100 * SkillLevels<SKILL_BEAT_UP, SkillColumn::Damage>()[point - 1] / 100;
        Require(beat.attack.Power == full && beat.area.Power == full / 2, "Beat Up damage split mismatch");
        Require(beat.area.TargetCount == 2 && beat.area.dwTarObjectSerial[0] != 101 && beat.area.dwTarObjectSerial[1] != 101,
            "Beat Up's target stayed in the splash");

        RangeHit poison(SKILL_PLAY_POLLUTION, point, SkillLevels<SKILL_POLLUTION, SkillColumn::Hits>()[point - 1], 0, 400, 600);
        Require(rsSetSkillRangeAttack(assassin.get(), nullptr, &poison.attack, &poison.area, &poison.packet) &&
            poison.area.AttackState == 106 && poison.area.Power >= 200 && poison.area.Power <= 300,
            "Pollution's hit is not half the weapon damage with poison");
        RangeHit crowd(SKILL_PLAY_POLLUTION, point, SkillLevels<SKILL_POLLUTION, SkillColumn::Hits>()[point - 1] + 1);
        Require(!rsSetSkillRangeAttack(assassin.get(), nullptr, &crowd.attack, &crowd.area, &crowd.packet),
            "Pollution exceeded its target count");
        RangeHit spear(SKILL_PLAY_POLLUTION, point, 1);
        Require(!rsSetSkillRangeAttack(pikeman.get(), nullptr, &spear.attack, &spear.area, &spear.packet),
            "Another class used Pollution");

        RangeHit foreign(SKILL_PLAY_SOUL_SHOCK, point, 3);
        Require(!rsSetSkillRangeAttack(pikeman.get(), nullptr, &foreign.attack, &foreign.area, &foreign.packet),
            "Another class used an Assassin area");
    }
}

void TestWispWeakening()
{
    auto monster = Monster(102);
    monster->smCharInfo.Resistance[sITEMINFO_BIONIC] = 50;
    ApplyHolyMind(monster.get(), SkillLevels<SKILL_WISP, SkillColumn::Damage>()[9], SkillLevels<SKILL_WISP, SkillColumn::Time>()[9]);
    Require(monster->PlayHolyMind[0] == SkillLevels<SKILL_WISP, SkillColumn::Damage>()[9] && monster->PlayHolyMind[1] == (SkillLevels<SKILL_WISP, SkillColumn::Time>()[9] << 4) / 2,
        "Wisp ignored the monster's bionic resistance");
    auto immune = Monster(103);
    immune->smCharInfo.Resistance[sITEMINFO_BIONIC] = 100;
    ApplyHolyMind(immune.get(), SkillLevels<SKILL_WISP, SkillColumn::Damage>()[9], SkillLevels<SKILL_WISP, SkillColumn::Time>()[9]);
    Require(immune->PlayHolyMind[1] == 0, "A bionic-immune monster was weakened");
}

void TestStealth()
{
    auto assassin = Player(JOBCODE_ASSASSIN, 80);
    auto pikeman = Player(JOBCODE_PIKEMAN, 80);
    for (DWORD point = 0; point < 10; ++point)
    {
        assassin->dwSkill_Vanish_Param = pikeman->dwSkill_Vanish_Param = point;
        Require(StealthDamagePercent(assassin.get()) == SkillLevels<SKILL_BLIND, SkillColumn::Damage>()[point] &&
            StealthSightPercent(assassin.get()) == SkillLevels<SKILL_BLIND, SkillColumn::Sight>()[point], "Blind does not read its own tables");
        Require(StealthDamagePercent(pikeman.get()) == SkillLevels<SKILL_VANISH, SkillColumn::Damage>()[point] &&
            StealthSightPercent(pikeman.get()) == SkillLevels<SKILL_VANISH, SkillColumn::Range>()[point], "Vanish tables changed");
        Require(SkillLevels<SKILL_BLIND, SkillColumn::Sight>()[point] < 0, "Blind must shrink monster sight");
    }
}

void TestTierFive()
{
    for (const int play : {SKILL_PLAY_SHADOW_BOMB, SKILL_PLAY_RISING_SLASH, SKILL_PLAY_VIOLENT_STAB, SKILL_PLAY_STORM})
        RequireTier(JOBCODE_ASSASSIN, play, 79);

    auto assassin = Player(JOBCODE_ASSASSIN, 90);
    auto pikeman = Player(JOBCODE_PIKEMAN, 90);
    auto monster = Monster(500);
    struct Boost { int play; const int* table; };
    const Boost boosts[] = {
        {SKILL_PLAY_RISING_SLASH, SkillLevels<SKILL_RISING_SLASH, SkillColumn::Damage>().data()}, {SKILL_PLAY_VIOLENT_STAB, SkillLevels<SKILL_VIOLENT_STAB, SkillColumn::Damage>().data()},
        {SKILL_PLAY_STORM, SkillLevels<SKILL_STORM, SkillColumn::Damage>().data()},
    };
    for (const auto& boost : boosts)
        for (int point = 1; point <= 10; ++point)
        {
            SingleHit hit(boost.play, point, 1000);
            Require(rsSetSkillAttack(assassin.get(), monster.get(), &hit.attack, &hit.packet) &&
                hit.attack.Power == 1000 + 1000 * boost.table[point - 1] / 100, "Assassin tier-5 boost mismatch");
            SingleHit other(boost.play, point, 1000);
            Require(!rsSetSkillAttack(pikeman.get(), monster.get(), &other.attack, &other.packet),
                "Another class used an Assassin tier-5 skill");
        }

    // Shadow Bomb: Land Mining's rate on its own roll, plus the attack damage (100), on at most MaxHits targets.
    for (int point = 1; point <= 10; ++point)
    {
        const int* damage = SkillLevelRanges<SKILL_SHADOW_BOMB, SkillColumn::Damage>()[point - 1].data();
        const int rate = SkillLevels<SKILL_LAND_MINING, SkillColumn::Rate>()[point - 1];
        RangeHit bomb(SKILL_PLAY_SHADOW_BOMB, point, SkillLevels<SKILL_SHADOW_BOMB, SkillColumn::MaxHits>()[point - 1]);
        Require(rsSetSkillRangeAttack(assassin.get(), nullptr, &bomb.attack, &bomb.area, &bomb.packet) &&
            bomb.area.AttackState == 0 && bomb.area.AttackSize == SkillLevels<SKILL_SHADOW_BOMB, SkillColumn::Range>()[point - 1] &&
            bomb.area.Power >= damage[0] + damage[0] * rate / 100 + 100 &&
            bomb.area.Power <= damage[1] + damage[1] * rate / 100 + 100, "Shadow Bomb damage mismatch");
        RangeHit crowded(SKILL_PLAY_SHADOW_BOMB, point, SkillLevels<SKILL_SHADOW_BOMB, SkillColumn::MaxHits>()[point - 1] + 1);
        Require(!rsSetSkillRangeAttack(assassin.get(), nullptr, &crowded.attack, &crowded.area, &crowded.packet),
            "Shadow Bomb hit more than its maximum");
        RangeHit foreign(SKILL_PLAY_SHADOW_BOMB, point, 1);
        Require(!rsSetSkillRangeAttack(pikeman.get(), nullptr, &foreign.attack, &foreign.area, &foreign.packet),
            "Another class used Shadow Bomb");
    }
}
}

int RunAssassinSkillServerTests()
{
    TestTierLevels();
    TestSingleTarget();
    TestRange();
    TestWispWeakening();
    TestStealth();
    TestTierFive();
    std::cout << "Assassin skills: tiers, hits, areas, Wisp, stealth and tier 5 checked on the server.\n";
    return 0;
}
