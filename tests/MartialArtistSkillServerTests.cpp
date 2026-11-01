#include "SkillServerFixtures.h"

#include <iostream>

using namespace SkillServerFixtures;

namespace
{
void TestTierLevels()
{
    struct Tier { int play; int level; };
    const Tier tiers[] = {
        {SKILL_PLAY_LOW_KICK, 9}, {SKILL_PLAY_DOUBLE_BACKSPIN_BLOW, 9}, {SKILL_PLAY_HYPER_PUNCH, 9},
        {SKILL_PLAY_RAGE, 19}, {SKILL_PLAY_TWISTER_KICK, 19}, {SKILL_PLAY_ELBOW_RUSH, 19},
        {SKILL_PLAY_DEEP_BREATH, 39}, {SKILL_PLAY_TIGER_CANNON, 39}, {SKILL_PLAY_WAR_CRY, 39}, {SKILL_PLAY_LEAP_SMASH, 39},
        {SKILL_PLAY_BARRAGE, 59}, {SKILL_PLAY_NERVES_OF_STEEL, 59}, {SKILL_PLAY_SHOULDER_CHARGE, 59},
        {SKILL_PLAY_TYPHOON_KICK, 59},
    };
    for (const auto& tier : tiers)
    {
        RequireTier(JOBCODE_MARTIALARTIST, tier.play, tier.level);
        const int tierOf = tier.level == 9 ? 1 : tier.level == 19 ? 2 : tier.level == 39 ? 3 : 4;
        Require(ClassSkillTier(tier.play) == tierOf, "Martial Artist tier table");
    }
    // The other classes keep the low-nibble rule.
    Require(ClassSkillTier(SKILL_PLAY_STINGER) == 0 && ClassSkillTier(SKILL_PLAY_DARK_BOLT) == 0, "a nibble skill got a class tier");
}

void TestStrikes()
{
    auto martial = Player(JOBCODE_MARTIALARTIST, 80);
    auto fighter = Player(JOBCODE_FIGHTER, 80);
    auto monster = Monster(100);
    monster->smCharInfo.Brood = smCHAR_MONSTER_UNDEAD;

    struct Boost { int play; const int* table; };
    const Boost boosts[] = {
        {SKILL_PLAY_DOUBLE_BACKSPIN_BLOW, SkillLevels<SKILL_DOUBLE_BACKSPIN_BLOW, SkillColumn::Damage>().data()}, {SKILL_PLAY_HYPER_PUNCH, SkillLevels<SKILL_HYPER_PUNCH, SkillColumn::Damage>().data()},
        {SKILL_PLAY_TWISTER_KICK, SkillLevels<SKILL_TWISTER_KICK, SkillColumn::Damage>().data()}, {SKILL_PLAY_TIGER_CANNON, SkillLevels<SKILL_TIGER_CANNON, SkillColumn::Damage>().data()},
        {SKILL_PLAY_LEAP_SMASH, SkillLevels<SKILL_LEAP_SMASH, SkillColumn::Damage>().data()}, {SKILL_PLAY_BARRAGE, SkillLevels<SKILL_BARRAGE, SkillColumn::Damage>().data()},
        {SKILL_PLAY_SHOULDER_CHARGE, SkillLevels<SKILL_SHOULDER_CHARGE, SkillColumn::Damage>().data()}, {SKILL_PLAY_TYPHOON_KICK, SkillLevels<SKILL_TYPHOON_KICK, SkillColumn::Damage>().data()},
    };
    for (const auto& boost : boosts)
        for (int point = 1; point <= 10; ++point)
        {
            SingleHit hit(boost.play, point, 1000);
            hit.packet.Critical[0] = 20;
            Require(rsSetSkillAttack(martial.get(), monster.get(), &hit.attack, &hit.packet), "Martial Artist hit refused");
            Require(hit.attack.Power == 1000 + 1000 * boost.table[point - 1] / 100, "Damage boost mismatch");
            int critical = 20;
            if (boost.play == SKILL_PLAY_TWISTER_KICK) critical += 20 * SkillLevels<SKILL_TWISTER_KICK, SkillColumn::Critical>()[point - 1] / 100;
            if (boost.play == SKILL_PLAY_SHOULDER_CHARGE) critical += 20 * SkillLevels<SKILL_SHOULDER_CHARGE, SkillColumn::Critical>()[point - 1] / 100;
            Require(hit.packet.Critical[0] == critical, "Critical bonus mismatch");
            SingleHit other(boost.play, point, 1000);
            Require(!rsSetSkillAttack(fighter.get(), monster.get(), &other.attack, &other.packet),
                "Another class used a Martial Artist skill");
        }

    // Brood bonuses: Twister Kick on normal monsters, Leap Smash on demons, Low Kick on mutants and mechanics.
    struct Brood { int play; int brood; };
    const Brood broods[] = {
        {SKILL_PLAY_TWISTER_KICK, smCHAR_MONSTER_NORMAL}, {SKILL_PLAY_LEAP_SMASH, smCHAR_MONSTER_DEMON},
    };
    for (const auto& brood : broods)
    {
        monster->smCharInfo.Brood = brood.brood;
        SingleHit hit(brood.play, 10, 1000);
        rsSetSkillAttack(martial.get(), monster.get(), &hit.attack, &hit.packet);
        const int boosted = 1000 + 1000 * (brood.play == SKILL_PLAY_LEAP_SMASH ? SkillLevels<SKILL_LEAP_SMASH, SkillColumn::Damage>()[9] : SkillLevels<SKILL_TWISTER_KICK, SkillColumn::Damage>()[9]) / 100;
        Require(hit.attack.Power == boosted + boosted * 30 / 100, "Brood bonus missing");
    }
    for (int point = 1; point <= 10; ++point)
    {
        const int low = SkillLevelRanges<SKILL_LOW_KICK, SkillColumn::Damage>()[point - 1][0], high = SkillLevelRanges<SKILL_LOW_KICK, SkillColumn::Damage>()[point - 1][1];
        monster->smCharInfo.Brood = smCHAR_MONSTER_UNDEAD;
        SingleHit plain(SKILL_PLAY_LOW_KICK, point, 1000);
        Require(rsSetSkillAttack(martial.get(), monster.get(), &plain.attack, &plain.packet), "Low Kick refused");
        Require(plain.attack.Power >= 1000 + low && plain.attack.Power <= 1000 + high, "Low Kick damage out of range");
        for (int brood : {smCHAR_MONSTER_MUTANT, smCHAR_MONSTER_MECHANIC})
        {
            monster->smCharInfo.Brood = brood;
            SingleHit hit(SKILL_PLAY_LOW_KICK, point, 1000);
            rsSetSkillAttack(martial.get(), monster.get(), &hit.attack, &hit.packet);
            Require(hit.attack.Power >= (1000 + low) * 130 / 100 && hit.attack.Power <= (1000 + high) * 130 / 100,
                "Low Kick bonus against mutants and mechanics missing");
        }
    }
}

void TestAreasAndWarCry()
{
    auto martial = Player(JOBCODE_MARTIALARTIST, 80);
    auto pikeman = Player(JOBCODE_PIKEMAN, 80);
    for (int point = 1; point <= 10; ++point)
    {
        RangeHit rush(SKILL_PLAY_ELBOW_RUSH, point, 3, 0, 400, 400);
        rush.packet.Power[0] = rush.packet.Power[1] = 400;
        Require(rsSetSkillRangeAttack(martial.get(), nullptr, &rush.attack, &rush.area, &rush.packet) &&
            rush.area.AttackState == 0 && rush.area.Power == 400 + 400 * SkillLevels<SKILL_ELBOW_RUSH, SkillColumn::Damage>()[point - 1] / 100,
            "Elbow Rush damage mismatch");
        RangeHit foreign(SKILL_PLAY_ELBOW_RUSH, point, 3);
        Require(!rsSetSkillRangeAttack(pikeman.get(), nullptr, &foreign.attack, &foreign.area, &foreign.packet),
            "Another class used Elbow Rush");

        auto target = Monster(200 + point);
        target->smCharInfo.Attack_Damage[0] = 100;
        target->smCharInfo.Attack_Damage[1] = 200;
        RangeHit cry(SKILL_PLAY_WAR_CRY, point, 3);
        Require(rsSetSkillRangeAttack(martial.get(), target.get(), &cry.attack, &cry.area, &cry.packet) &&
            cry.attack.Power == 0 && cry.area.Power == 0 && cry.area.AttackState == 11 &&
            cry.area.AttackSize == SkillLevels<SKILL_WAR_CRY, SkillColumn::Range>()[point - 1], "War Cry is not a weakening area");
        // Only the range-checked area targets are weakened, never the packet's main target directly.
        Require(!target->dwWarCryTime && target->smCharInfo.Attack_Damage[0] == 100 && target->smCharInfo.Attack_Damage[1] == 200,
            "War Cry weakened the clicked monster without a range check");
    }

    auto monster = Monster(300);
    monster->smCharInfo.Attack_Damage[0] = 100;
    monster->smCharInfo.Attack_Damage[1] = 200;
    rsApplyWarCry(monster.get(), 9);
    rsApplyWarCry(monster.get(), 9);
    Require(monster->smCharInfo.Attack_Damage[0] == 100 - 100 * SkillLevels<SKILL_WAR_CRY, SkillColumn::Damage>()[9] / 100 &&
        monster->smCharInfo.Attack_Damage[1] == 200 - 200 * SkillLevels<SKILL_WAR_CRY, SkillColumn::Damage>()[9] / 100 &&
        monster->WarCryCritical == SkillLevels<SKILL_WAR_CRY, SkillColumn::Critical>()[9], "War Cry stacked or missed its values");
    rsUpdateWarCry(monster.get());
    Require(monster->dwWarCryTime != 0, "War Cry ended early");
    dwPlayServTime += SkillLevels<SKILL_WAR_CRY, SkillColumn::Time>()[9] * 1000;
    rsUpdateWarCry(monster.get());
    Require(!monster->dwWarCryTime && monster->smCharInfo.Attack_Damage[0] == 100 && monster->smCharInfo.Attack_Damage[1] == 200,
        "War Cry did not restore the monster");

    auto immune = Monster(301);
    immune->smCharInfo.Resistance[sITEMINFO_BIONIC] = 100;
    rsApplyWarCry(immune.get(), 9);
    Require(!immune->dwWarCryTime, "A bionic-immune monster was weakened");
    auto resistant = Monster(302);
    resistant->smCharInfo.Resistance[sITEMINFO_BIONIC] = 90;
    rsApplyWarCry(resistant.get(), 9);
    Require(resistant->dwWarCryTime == dwPlayServTime + SkillLevels<SKILL_WAR_CRY, SkillColumn::Time>()[9] * 1000, "Resistance shortened War Cry");
}

void TestNervesOfSteel()
{
    auto martial = Player(JOBCODE_MARTIALARTIST, 80);
    martial->dwSkill_NervesOfSteel_Time = dwPlayServTime + 60000;
    martial->dwSkill_NervesOfSteel_Param = 9;
    int power = 100;
    Require(rsAbsorbByBuff(martial->dwSkill_NervesOfSteel_Time, martial->dwSkill_NervesOfSteel_Param, SkillLevels<SKILL_NERVES_OF_STEEL, SkillColumn::Absorb>().data(), power) &&
        power == 100 - SkillLevels<SKILL_NERVES_OF_STEEL, SkillColumn::Absorb>()[9], "Nerves of Steel absorption");
    power = SkillLevels<SKILL_NERVES_OF_STEEL, SkillColumn::Absorb>()[9] - 1;
    Require(!rsAbsorbByBuff(martial->dwSkill_NervesOfSteel_Time, martial->dwSkill_NervesOfSteel_Param, SkillLevels<SKILL_NERVES_OF_STEEL, SkillColumn::Absorb>().data(), power),
        "an absorbed hit was kept");
    dwPlayServTime += 60000;
    power = 100;
    Require(rsAbsorbByBuff(martial->dwSkill_NervesOfSteel_Time, martial->dwSkill_NervesOfSteel_Param, SkillLevels<SKILL_NERVES_OF_STEEL, SkillColumn::Absorb>().data(), power) &&
        power == 100 && !martial->dwSkill_NervesOfSteel_Time, "an expired buff absorbed");
}

void TestTierFive()
{
    for (const int play : {SKILL_PLAY_HUNTING_HAWK, SKILL_PLAY_LINE_BREAK, SKILL_PLAY_HARD_TRAINING})
    {
        RequireTier(JOBCODE_MARTIALARTIST, play, 79);
        Require(ClassSkillTier(play) == 5, "Martial Artist tier-5 table");
    }

    auto martial = Player(JOBCODE_MARTIALARTIST, 90);
    auto fighter = Player(JOBCODE_FIGHTER, 90);
    auto monster = Monster(700);
    for (int point = 1; point <= 10; ++point)
    {
        SingleHit hawk(SKILL_PLAY_HUNTING_HAWK, point, 1000);
        Require(rsSetSkillAttack(martial.get(), monster.get(), &hawk.attack, &hawk.packet) &&
            hawk.attack.Power == 1000 + 1000 * SkillLevels<SKILL_HUNTING_HAWK, SkillColumn::Damage>()[point - 1] / 100, "Hunting Hawk boost mismatch");
        SingleHit stomp(SKILL_PLAY_LINE_BREAK, point, 1000);
        Require(rsSetSkillAttack(martial.get(), monster.get(), &stomp.attack, &stomp.packet) &&
            stomp.attack.Power == 1000 + 1000 * SkillLevels<SKILL_LINE_BREAK, SkillColumn::Rate>()[point - 1] / 100, "Line Break hit mismatch");
        SingleHit other(SKILL_PLAY_HUNTING_HAWK, point, 1000);
        Require(!rsSetSkillAttack(fighter.get(), monster.get(), &other.attack, &other.packet), "Another class used Hunting Hawk");

        const int* damage = SkillLevelRanges<SKILL_LINE_BREAK, SkillColumn::Damage>()[point - 1].data();
        const int rate = SkillLevels<SKILL_LINE_BREAK, SkillColumn::Rate>()[point - 1];
        RangeHit area(SKILL_PLAY_LINE_BREAK, point, SkillLevels<SKILL_LINE_BREAK, SkillColumn::MaxHits>()[point - 1]);
        Require(rsSetSkillRangeAttack(martial.get(), nullptr, &area.attack, &area.area, &area.packet) &&
            area.area.AttackState == 0 && area.area.AttackSize == SkillLevels<SKILL_LINE_BREAK, SkillColumn::Range>()[point - 1] &&
            area.area.Power >= damage[0] + damage[0] * rate / 100 + 100 &&
            area.area.Power <= damage[1] + damage[1] * rate / 100 + 100, "Line Break area mismatch");
        RangeHit crowded(SKILL_PLAY_LINE_BREAK, point, SkillLevels<SKILL_LINE_BREAK, SkillColumn::MaxHits>()[point - 1] + 1);
        Require(!rsSetSkillRangeAttack(martial.get(), nullptr, &crowded.attack, &crowded.area, &crowded.packet),
            "Line Break hit more than its maximum");
    }
}
}

int RunMartialArtistSkillServerTests()
{
    dwPlayServTime = 100000;
    TestTierLevels();
    TestStrikes();
    TestAreasAndWarCry();
    TestNervesOfSteel();
    TestTierFive();
    std::cout << "Martial Artist skills: tiers, strikes, areas, War Cry and Nerves of Steel checked on the server.\n";
    return 0;
}
