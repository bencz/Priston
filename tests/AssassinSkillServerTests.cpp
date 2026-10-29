#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "game/world/playsub.h"
#include "game/world/field.h"
#include "network/dispatch/netplay.h"
#include "Server/onserver.h"
#include "Server/svr_Damage.h"

#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
void Require(bool ok, const std::string& message)
{
    if (!ok) throw std::runtime_error(message);
}

std::unique_ptr<rsPLAYINFO> Player(int job, int level)
{
    auto player = std::make_unique<rsPLAYINFO>();
    ZeroMemory(player.get(), sizeof(rsPLAYINFO));
    player->smCharInfo.JOB_CODE = job;
    player->smCharInfo.Level = level;
    return player;
}

int SkillCode(int play, int point) { return play | (point << 8); }

struct SingleHit
{
    TRANS_ATTACKDATA attack{};
    TRANS_ATTACKDATA2 packet{};
    SingleHit(int play, int point, int power)
    {
        attack.Power = power;
        attack.AttackState = 1;
        packet.SkillCode = SkillCode(play, point);
    }
};

struct RangeHit
{
    TRANS_ATTACKDATA attack{};
    TRANS_SKIL_ATTACKDATA area{};
    TRANS_SKIL_ATTACKDATA2 packet{};
    RangeHit(int play, int point, int targets)
    {
        packet.SkillCode = SkillCode(play, point);
        packet.Power[0] = 100;
        packet.Power[1] = 100;
        area.TargetCount = targets;
    }
};

void TestTierLevels()
{
    struct Tier { int play; int level; };
    // Required level is one above the server's tier floor (rsCheckSkillLevel).
    const Tier tiers[] = {
        {SKILL_PLAY_STINGER, 9}, {SKILL_PLAY_RUNNING_HIT, 9}, {SKILL_PLAY_WISP, 9},
        {SKILL_PLAY_VENOM_TALON, 19}, {SKILL_PLAY_ALAS, 19}, {SKILL_PLAY_SOUL_SHOCK, 19},
        {SKILL_PLAY_SORE_SWORD, 39}, {SKILL_PLAY_BEAT_UP, 39}, {SKILL_PLAY_INPES, 39}, {SKILL_PLAY_BLIND, 39},
        {SKILL_PLAY_FROST_WIND, 59}, {SKILL_PLAY_POLLUTION, 59}, {SKILL_PLAY_PASTING_SHADOW, 59},
    };
    for (const auto& tier : tiers)
    {
        Require(!rsCheckSkillLevel(Player(JOBCODE_ASSASSIN, tier.level - 1).get(), tier.play),
            "Assassin skill accepted below its tier: " + std::to_string(tier.play));
        Require(rsCheckSkillLevel(Player(JOBCODE_ASSASSIN, tier.level).get(), tier.play),
            "Assassin skill rejected at its tier: " + std::to_string(tier.play));
    }
}

void TestSingleTarget()
{
    auto assassin = Player(JOBCODE_ASSASSIN, 80);
    auto fighter = Player(JOBCODE_FIGHTER, 80);
    auto monster = std::make_unique<smCHAR>();
    monster->smCharInfo.Brood = smCHAR_MONSTER_UNDEAD;

    struct Boost { int play; const int* table; };
    const Boost boosts[] = {
        {SKILL_PLAY_RUNNING_HIT, Running_Hit_Damage}, {SKILL_PLAY_VENOM_TALON, Venom_Talon_Damage},
        {SKILL_PLAY_SORE_SWORD, Sore_Sword_Damage}, {SKILL_PLAY_BEAT_UP, Beat_Up_Damage},
        {SKILL_PLAY_FROST_WIND, Frost_Wind_Damage},
    };
    for (const auto& boost : boosts)
        for (int point = 1; point <= 10; ++point)
        {
            SingleHit hit(boost.play, point, 1000);
            Require(rsSetSkillAttack(assassin.get(), monster.get(), &hit.attack, &hit.packet), "Assassin hit refused");
            Require(hit.attack.Power == 1000 + 1000 * boost.table[point - 1] / 100, "Damage boost mismatch");
            SingleHit other(boost.play, point, 1000);
            Require(!rsSetSkillAttack(fighter.get(), monster.get(), &other.attack, &other.packet),
                "Another class used an Assassin skill");
        }

    for (int point = 1; point <= 10; ++point)
    {
        const int low = Stinger_Damage[point - 1][0], high = Stinger_Damage[point - 1][1];
        SingleHit undead(SKILL_PLAY_STINGER, point, 1000);
        Require(rsSetSkillAttack(assassin.get(), monster.get(), &undead.attack, &undead.packet), "Stinger refused");
        Require(undead.attack.Power >= 1000 + low && undead.attack.Power <= 1000 + high, "Stinger damage out of range");
        Require((undead.attack.AttackState & 0xFFFF) == 2, "Stinger lost its critical display");

        monster->smCharInfo.Brood = smCHAR_MONSTER_MUTANT;
        SingleHit mutant(SKILL_PLAY_STINGER, point, 1000);
        rsSetSkillAttack(assassin.get(), monster.get(), &mutant.attack, &mutant.packet);
        Require(mutant.attack.Power >= (1000 + low) * 130 / 100 && mutant.attack.Power <= (1000 + high) * 130 / 100,
            "Stinger bonus against mutants missing");
        monster->smCharInfo.Brood = smCHAR_MONSTER_UNDEAD;
    }

    SingleHit shadow(SKILL_PLAY_PASTING_SHADOW, 10, 1000);
    Require(rsSetSkillAttack(assassin.get(), monster.get(), &shadow.attack, &shadow.packet) && shadow.attack.Power == 1000,
        "Pasting Shadow changed the hit damage");
}

void TestRange()
{
    auto assassin = Player(JOBCODE_ASSASSIN, 80);
    auto pikeman = Player(JOBCODE_PIKEMAN, 80);
    for (int point = 1; point <= 10; ++point)
    {
        RangeHit shock(SKILL_PLAY_SOUL_SHOCK, point, 3);
        Require(rsSetSkillRangeAttack(assassin.get(), nullptr, &shock.attack, &shock.area, &shock.packet) &&
            shock.area.AttackState == 2 && shock.area.AttackSize == Soul_Shock_Range[point - 1] &&
            shock.area.Power == Soul_Shock_Time[point - 1], "Soul Shock is not a stun area");

        RangeHit wisp(SKILL_PLAY_WISP, point, 3);
        Require(rsSetSkillRangeAttack(assassin.get(), nullptr, &wisp.attack, &wisp.area, &wisp.packet) &&
            wisp.area.AttackState == 8 && wisp.area.AttackSize == Wisp_Range[point - 1] && wisp.area.Power == 0,
            "Wisp is not a weakening area");

        RangeHit beat(SKILL_PLAY_BEAT_UP, point, 3);
        Require(rsSetSkillRangeAttack(assassin.get(), nullptr, &beat.attack, &beat.area, &beat.packet) &&
            beat.area.AttackState == 0 && beat.area.AttackSize == Beat_Up_Range &&
            beat.area.Power == 100 + 100 * Beat_Up_Damage[point - 1] / 100, "Beat Up shock wave mismatch");

        RangeHit poison(SKILL_PLAY_POLLUTION, point, Pollution_Hits[point - 1]);
        Require(rsSetSkillRangeAttack(assassin.get(), nullptr, &poison.attack, &poison.area, &poison.packet) &&
            poison.area.AttackState == 106 && poison.area.AttackSize == Pollution_Range[point - 1] &&
            poison.area.Power >= Pollution_Damage[point - 1][0] && poison.area.Power <= Pollution_Damage[point - 1][1],
            "Pollution is not a poison area");
        RangeHit crowd(SKILL_PLAY_POLLUTION, point, Pollution_Hits[point - 1] + 1);
        Require(!rsSetSkillRangeAttack(assassin.get(), nullptr, &crowd.attack, &crowd.area, &crowd.packet),
            "Pollution exceeded its target count");

        RangeHit foreign(SKILL_PLAY_WISP, point, 3);
        Require(!rsSetSkillRangeAttack(pikeman.get(), nullptr, &foreign.attack, &foreign.area, &foreign.packet),
            "Another class used an Assassin area");
    }
}

void TestWispWeakening()
{
    auto monster = std::make_unique<smCHAR>();
    monster->smCharInfo.Resistance[sITEMINFO_BIONIC] = 50;
    ApplyHolyMind(monster.get(), Wisp_Damage[9], Wisp_Time[9]);
    Require(monster->PlayHolyMind[0] == Wisp_Damage[9] && monster->PlayHolyMind[1] == (Wisp_Time[9] << 4) / 2,
        "Wisp ignored the monster's bionic resistance");
    auto immune = std::make_unique<smCHAR>();
    immune->smCharInfo.Resistance[sITEMINFO_BIONIC] = 100;
    ApplyHolyMind(immune.get(), Wisp_Damage[9], Wisp_Time[9]);
    Require(immune->PlayHolyMind[1] == 0, "A bionic-immune monster was weakened");
}

void TestStealth()
{
    auto assassin = Player(JOBCODE_ASSASSIN, 80);
    auto pikeman = Player(JOBCODE_PIKEMAN, 80);
    for (DWORD point = 0; point < 10; ++point)
    {
        assassin->dwSkill_Vanish_Param = pikeman->dwSkill_Vanish_Param = point;
        Require(StealthDamagePercent(assassin.get()) == Blind_Damage[point] &&
            StealthSightPercent(assassin.get()) == Blind_Sight[point], "Blind does not read its own tables");
        Require(StealthDamagePercent(pikeman.get()) == Vanish_Damage[point] &&
            StealthSightPercent(pikeman.get()) == Vanish_Range[point], "Vanish tables changed");
        Require(Blind_Sight[point] < 0, "Blind must shrink monster sight");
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
    std::cout << "Assassin skills: tiers, hits, areas, Wisp and stealth checked on the server.\n";
    return 0;
}
