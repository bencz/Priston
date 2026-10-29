#include "SkillServerFixtures.h"

#include <iostream>

using namespace SkillServerFixtures;

// The eight original classes' tier-5 skills on the server (rsSetSkillAttack, rsSetSkillRangeAttack,
// rsSetSkillPlus, the hit effects and the damage taken).
namespace
{
void TestTierLevels()
{
    struct Tier { int job; int play; };
    const Tier tiers[] = {
        {JOBCODE_MECHANICIAN, SKILL_PLAY_LAND_MINING}, {JOBCODE_MECHANICIAN, SKILL_PLAY_HYPER_SONIC},
        {JOBCODE_MECHANICIAN, SKILL_PLAY_ROLLING_SMASH}, {JOBCODE_MECHANICIAN, SKILL_PLAY_POWER_ENHANCEMENT},
        {JOBCODE_FIGHTER, SKILL_PLAY_DOWN_HIT}, {JOBCODE_FIGHTER, SKILL_PLAY_POWER_DASH},
        {JOBCODE_FIGHTER, SKILL_PLAY_MORTAL_BLOW}, {JOBCODE_FIGHTER, SKILL_PLAY_BLOODY_BERSERKER},
    };
    for (const auto& tier : tiers)
    {
        RequireTier(tier.job, tier.play, 79);
        Require(ClassSkillTier(tier.play) == 5, "Tier-5 table");
    }
}

void TestStrikes()
{
    auto mechanician = Player(JOBCODE_MECHANICIAN, 90);
    auto fighter = Player(JOBCODE_FIGHTER, 90);
    auto monster = Monster(800);
    struct Boost { int play; const int* table; rsPLAYINFO* owner; rsPLAYINFO* other; };
    const Boost boosts[] = {
        {SKILL_PLAY_ROLLING_SMASH, Rolling_Smash_Damage, mechanician.get(), fighter.get()},
        {SKILL_PLAY_DOWN_HIT, Down_Hit_Damage, fighter.get(), mechanician.get()},
        {SKILL_PLAY_POWER_DASH, Power_Dash_Damage, fighter.get(), mechanician.get()},
    };
    for (const auto& boost : boosts)
        for (int point = 1; point <= 10; ++point)
        {
            SingleHit hit(boost.play, point, 1000);
            Require(rsSetSkillAttack(boost.owner, monster.get(), &hit.attack, &hit.packet) &&
                hit.attack.Power == 1000 + 1000 * boost.table[point - 1] / 100, "Tier-5 strike boost mismatch");
            SingleHit other(boost.play, point, 1000);
            Require(!rsSetSkillAttack(boost.other, monster.get(), &other.attack, &other.packet), "Another class used a tier-5 strike");
        }
}

void TestPowerDashStun()
{
    auto fighter = Player(JOBCODE_FIGHTER, 90);
    for (int point = 1; point <= 10; ++point)
    {
        auto monster = Monster(900 + point);
        rsSkillHitEffect(fighter.get(), monster.get(), SkillCode(SKILL_PLAY_POWER_DASH, point));
        Require(monster->PlayStunCount == Power_Dash_Time[point - 1] << 4, "Power Dash stun mismatch");
    }
    auto boss = Monster(950);
    boss->smCharInfo.wPlayClass[0] = 1;
    rsSkillHitEffect(fighter.get(), boss.get(), SkillCode(SKILL_PLAY_POWER_DASH, 10));
    Require(boss->PlayStunCount == 0, "A boss was stunned by Power Dash");
    auto knight = Player(JOBCODE_KNIGHT, 90);
    auto monster = Monster(960);
    rsSkillHitEffect(knight.get(), monster.get(), SkillCode(SKILL_PLAY_POWER_DASH, 10));
    Require(monster->PlayStunCount == 0, "Another class stunned with Power Dash");
}

void TestAreas()
{
    auto mechanician = Player(JOBCODE_MECHANICIAN, 90);
    auto fighter = Player(JOBCODE_FIGHTER, 90);
    for (int point = 1; point <= 10; ++point)
    {
        // Land Mining: its rate on the mine roll, plus the attack damage (100), on at most MaxHits targets.
        const int* mine = Land_Mining_Damage[point - 1];
        const int rate = Land_Mining_Rate[point - 1];
        RangeHit mining(SKILL_PLAY_LAND_MINING, point, Land_Mining_MaxHits[point - 1]);
        Require(rsSetSkillRangeAttack(mechanician.get(), nullptr, &mining.attack, &mining.area, &mining.packet) &&
            mining.area.AttackSize == Land_Mining_Range[point - 1] && mining.area.AttackState == 0 &&
            mining.area.Power >= mine[0] + mine[0] * rate / 100 + 100 && mining.area.Power <= mine[1] + mine[1] * rate / 100 + 100,
            "Land Mining damage mismatch");
        RangeHit crowded(SKILL_PLAY_LAND_MINING, point, Land_Mining_MaxHits[point - 1] + 1);
        Require(!rsSetSkillRangeAttack(mechanician.get(), nullptr, &crowded.attack, &crowded.area, &crowded.packet),
            "Land Mining hit more than its maximum");

        // Mortal Blow: the main target's roll raised by its rate, a flat roll on up to MaxHits+1 targets.
        const int* blow = Mortal_Blow_AreaDamage[point - 1];
        RangeHit mortal(SKILL_PLAY_MORTAL_BLOW, point, Mortal_Blow_MaxHits[point - 1] + 1);
        Require(rsSetSkillRangeAttack(fighter.get(), nullptr, &mortal.attack, &mortal.area, &mortal.packet) &&
            mortal.attack.Power == 100 + 100 * Mortal_Blow_Damage[point - 1] / 100 &&
            mortal.area.AttackSize == Mortal_Blow_Range[point - 1] && mortal.area.AttackState == 0 &&
            mortal.area.Power >= blow[0] && mortal.area.Power <= blow[1], "Mortal Blow damage mismatch");
        RangeHit beyond(SKILL_PLAY_MORTAL_BLOW, point, Mortal_Blow_MaxHits[point - 1] + 2);
        Require(!rsSetSkillRangeAttack(fighter.get(), nullptr, &beyond.attack, &beyond.area, &beyond.packet),
            "Mortal Blow hit more than its maximum");

        // Cyclone Strike shares the rule and keeps its own tables.
        const int* cyclone = Cyclone_Strike_AreaDamage[point - 1];
        RangeHit strike(SKILL_PLAY_CYCLONE_STRIKE, point, Cyclone_Strike_AttackNum[point - 1] + 1);
        Require(rsSetSkillRangeAttack(fighter.get(), nullptr, &strike.attack, &strike.area, &strike.packet) &&
            strike.attack.Power == 100 + 100 * Cyclone_Strike_DamagePercent[point - 1] / 100 &&
            strike.area.AttackSize == Cyclone_Strike_Area[point - 1] &&
            strike.area.Power >= cyclone[0] && strike.area.Power <= cyclone[1], "Cyclone Strike changed");
    }
}

void TestPowerEnhancement()
{
    auto monster = Monster(1000);
    for (int point = 1; point <= 10; ++point)
    {
        const int percent = Power_Enhancement_Damage[point - 1];
        auto caster = Player(JOBCODE_MECHANICIAN, 90);
        caster->dwSkill_PowerEnhancement_Time = dwPlayServTime + 60000;
        caster->dwSkill_PowerEnhancement_Param = point - 1;
        caster->dwSkill_PowerEnhancement_Caster = 1;

        SingleHit normal(0, 1, 0);
        normal.packet.SkillCode = 0;
        normal.packet.Power[0] = 1000;
        normal.packet.Power[1] = 1000;
        normal.packet.dwWeaponCode = sinWA1 | sin01;
        rsSetSkillPlus(caster.get(), monster.get(), &normal.attack, &normal.packet);
        Require(normal.attack.Power == 1000 + 1000 * percent / 100, "Power Enhancement on the caster's normal attack");

        // A skill hit is rolled from the raised damage, then boosted by the skill.
        SingleHit smash(SKILL_PLAY_ROLLING_SMASH, point, 1000);
        smash.packet.Power[0] = 1000;
        smash.packet.Power[1] = 1000;
        smash.packet.dwWeaponCode = sinWA1 | sin01;
        rsSetSkillAttack(caster.get(), monster.get(), &smash.attack, &smash.packet);
        const int raised = 1000 + 1000 * percent / 100;
        Require(smash.attack.Power == raised + raised * Rolling_Smash_Damage[point - 1] / 100, "Power Enhancement on a skill hit");

        // Without one of its weapons the Mechanician gains nothing.
        SingleHit staff(0, 1, 1000);
        staff.packet.SkillCode = 0;
        staff.packet.Power[0] = 1000;
        staff.packet.Power[1] = 1000;
        staff.packet.dwWeaponCode = sinWM1 | sin01;
        rsSetSkillPlus(caster.get(), monster.get(), &staff.attack, &staff.packet);
        Require(staff.attack.Power == 1000 && staff.packet.Power[1] == 1000, "Power Enhancement without its weapon");

        // A party member of any class: half of it on the maximum only.
        auto member = Player(JOBCODE_KNIGHT, 90);
        member->dwSkill_PowerEnhancement_Time = dwPlayServTime + 60000;
        member->dwSkill_PowerEnhancement_Param = point - 1;
        SingleHit share(0, 1, 0);
        share.packet.SkillCode = 0;
        share.packet.Power[0] = 1000;
        share.packet.Power[1] = 1000;
        share.packet.dwWeaponCode = sinWM1 | sin01;
        rsSetSkillPlus(member.get(), monster.get(), &share.attack, &share.packet);
        Require(share.packet.Power[0] == 1000 && share.packet.Power[1] == 1000 + 1000 * (percent >> 1) / 100,
            "Power Enhancement share of a party member");
    }
}

void TestBloodyBerserker()
{
    auto monster = Monster(1100);
    for (int point = 1; point <= 10; ++point)
    {
        auto fighter = Player(JOBCODE_FIGHTER, 90);
        fighter->dwSkill_BloodyBerserker_Time = dwPlayServTime + 60000;
        fighter->dwSkill_BloodyBerserker_Param = point - 1;
        SingleHit hit(SKILL_PLAY_DOWN_HIT, point, 1000);
        rsSetSkillPlus(fighter.get(), monster.get(), &hit.attack, &hit.packet);
        Require(hit.attack.Power == 1000 + Bloody_Berserker_Damage[point - 1], "Bloody Berserker flat damage");
        int taken = 100;
        Require(rsAbsorbByBuff(fighter->dwSkill_BloodyBerserker_Time, fighter->dwSkill_BloodyBerserker_Param,
            Bloody_Berserker_Absorb, taken) && taken == 100 - Bloody_Berserker_Absorb[point - 1], "Bloody Berserker damage taken");
    }
}
}

int RunTierFiveSkillServerTests()
{
    dwPlayServTime = 100000;
    TestTierLevels();
    TestStrikes();
    TestPowerDashStun();
    TestAreas();
    TestPowerEnhancement();
    TestBloodyBerserker();
    std::cout << "Original classes' tier 5: tiers, strikes, stun, areas and buffs checked on the server.\n";
    return 0;
}
