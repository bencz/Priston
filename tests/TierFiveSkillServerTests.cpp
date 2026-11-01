#include "SkillServerFixtures.h"

#include <iostream>

using namespace SkillServerFixtures;

int Server_AllocMemory();
int Server_RemoveMemory();
int rsRecvProcessSkill( rsPLAYINFO *lpPlayInfo , smTRANS_COMMAND *lpTransCommand );
int rsProcessSkillPartyUser( rsPLAYINFO *lpPlayInfo , TRANS_PARTY_SKILL *lpTransPartySkill );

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
        {JOBCODE_PIKEMAN, SKILL_PLAY_DANCING_REAPER}, {JOBCODE_PIKEMAN, SKILL_PLAY_FINAL_SPEAR},
        {JOBCODE_PIKEMAN, SKILL_PLAY_AMPLIFIED}, {JOBCODE_PIKEMAN, SKILL_PLAY_SIDE_SPIN_ATTACK},
        {JOBCODE_ARCHER, SKILL_PLAY_EVADE_SHOT}, {JOBCODE_ARCHER, SKILL_PLAY_THUNDER_ROOP},
        {JOBCODE_ARCHER, SKILL_PLAY_NATURE_SPLASH}, {JOBCODE_ARCHER, SKILL_PLAY_CIRCLE_TRAP},
        {JOBCODE_KNIGHT, SKILL_PLAY_SOUL_BREAKER}, {JOBCODE_KNIGHT, SKILL_PLAY_CRESCENT_MOON},
        {JOBCODE_KNIGHT, SKILL_PLAY_SAINT_BLADE}, {JOBCODE_KNIGHT, SKILL_PLAY_HOLY_BENEDIC},
        {JOBCODE_ATALANTA, SKILL_PLAY_TALARIA}, {JOBCODE_ATALANTA, SKILL_PLAY_GALAXY_COUP},
        {JOBCODE_ATALANTA, SKILL_PLAY_SUMMON_ARCUDA}, {JOBCODE_ATALANTA, SKILL_PLAY_SNIPPY_FEAR},
        {JOBCODE_PRIESTESS, SKILL_PLAY_SPIRIT_IMPACT}, {JOBCODE_PRIESTESS, SKILL_PLAY_PIERCING_ICE},
        {JOBCODE_PRIESTESS, SKILL_PLAY_SUMMON_RAMIEL}, {JOBCODE_PRIESTESS, SKILL_PLAY_BLESSING_KRISHNA},
        {JOBCODE_MAGICIAN, SKILL_PLAY_SILRAPHIM}, {JOBCODE_MAGICIAN, SKILL_PLAY_VIS_TENUS},
        {JOBCODE_MAGICIAN, SKILL_PLAY_PRIMA_IGNIS}, {JOBCODE_MAGICIAN, SKILL_PLAY_THIRD_ANIMA},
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
    auto pikeman = Player(JOBCODE_PIKEMAN, 90);
    auto archer = Player(JOBCODE_ARCHER, 90);
    auto knight = Player(JOBCODE_KNIGHT, 90);
    auto atalanta = Player(JOBCODE_ATALANTA, 90);
    auto monster = Monster(800);
    monster->smCharInfo.Brood = smCHAR_MONSTER_UNDEAD;
    struct Boost { int play; const int* table; rsPLAYINFO* owner; rsPLAYINFO* other; };
    const Boost boosts[] = {
        {SKILL_PLAY_ROLLING_SMASH, SkillLevels<SKILL_ROLLING_SMASH, SkillColumn::Damage>().data(), mechanician.get(), fighter.get()},
        {SKILL_PLAY_DOWN_HIT, SkillLevels<SKILL_DOWN_HIT, SkillColumn::Damage>().data(), fighter.get(), mechanician.get()},
        {SKILL_PLAY_POWER_DASH, SkillLevels<SKILL_POWER_DASH, SkillColumn::Damage>().data(), fighter.get(), mechanician.get()},
        {SKILL_PLAY_DANCING_REAPER, SkillLevels<SKILL_DANCING_REAPER, SkillColumn::Damage>().data(), pikeman.get(), archer.get()},
        {SKILL_PLAY_SIDE_SPIN_ATTACK, SkillLevels<SKILL_SIDE_SPIN_ATTACK, SkillColumn::Damage>().data(), pikeman.get(), archer.get()},
        {SKILL_PLAY_EVADE_SHOT, SkillLevels<SKILL_EVADE_SHOT, SkillColumn::Damage>().data(), archer.get(), pikeman.get()},
        {SKILL_PLAY_THUNDER_ROOP, SkillLevels<SKILL_THUNDER_ROOP, SkillColumn::Damage>().data(), archer.get(), pikeman.get()},
        {SKILL_PLAY_SOUL_BREAKER, SkillLevels<SKILL_SOUL_BREAKER, SkillColumn::Damage>().data(), knight.get(), atalanta.get()},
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

    // Saint Blade: its boost, then more on the undead (the test monster); Snippy Fear raises the critical by a part of it.
    for (int point = 1; point <= 10; ++point)
    {
        SingleHit blade(SKILL_PLAY_SAINT_BLADE, point, 1000);
        Require(rsSetSkillAttack(knight.get(), monster.get(), &blade.attack, &blade.packet), "Saint Blade refused");
        const int raised = 1000 + 1000 * SkillLevels<SKILL_SAINT_BLADE, SkillColumn::Damage>()[point - 1] / 100;
        Require(blade.attack.Power == raised + raised * SkillLevels<SKILL_SAINT_BLADE, SkillColumn::Undead>()[point - 1] / 100, "Saint Blade undead bonus");
        SingleHit fear(SKILL_PLAY_SNIPPY_FEAR, point, 1000);
        fear.packet.Critical[0] = 40;
        Require(rsSetSkillAttack(atalanta.get(), monster.get(), &fear.attack, &fear.packet) &&
            fear.attack.Power == 1000 + 1000 * SkillLevels<SKILL_SNIPPY_FEAR, SkillColumn::Damage>()[point - 1] / 100 &&
            fear.packet.Critical[0] == 40 + 40 * SkillLevels<SKILL_SNIPPY_FEAR, SkillColumn::Critical>()[point - 1] / 100, "Snippy Fear mismatch");
        SingleHit other(SKILL_PLAY_SNIPPY_FEAR, point, 1000);
        Require(!rsSetSkillAttack(knight.get(), monster.get(), &other.attack, &other.packet), "Another class used Snippy Fear");
    }

    // Thunder Roop takes 30% more from normal monsters.
    monster->smCharInfo.Brood = smCHAR_MONSTER_NORMAL;
    SingleHit roop(SKILL_PLAY_THUNDER_ROOP, 10, 1000);
    rsSetSkillAttack(archer.get(), monster.get(), &roop.attack, &roop.packet);
    const int boosted = 1000 + 1000 * SkillLevels<SKILL_THUNDER_ROOP, SkillColumn::Damage>()[9] / 100;
    Require(roop.attack.Power == boosted + boosted * 30 / 100, "Thunder Roop bonus on normal monsters");
}

void TestStunsAndDrain()
{
    auto archer = Player(JOBCODE_ARCHER, 90);
    for (int point = 1; point <= 10; ++point)
    {
        auto monster = Monster(1200 + point, 0);
        rsSkillHitEffect(archer.get(), monster.get(), SkillCode(SKILL_PLAY_EVADE_SHOT, point), monster->smCharInfo.Life[0]);
        Require(monster->PlayStopCount == SkillLevels<SKILL_EVADE_SHOT, SkillColumn::Time>()[point - 1] << 4, "Evade Shot hold mismatch");
    }
    for (const int playClass : {1, 2})
    {
        auto boss = Monster(1250 + playClass, 0);
        boss->smCharInfo.wPlayClass[0] = static_cast<short>(playClass);
        rsSkillHitEffect(archer.get(), boss.get(), SkillCode(SKILL_PLAY_EVADE_SHOT, 10), boss->smCharInfo.Life[0]);
        Require(boss->PlayStopCount == 0, "Evade Shot held a boss or a class-2 monster");
    }

    auto pikeman = Player(JOBCODE_PIKEMAN, 90);
    pikeman->smCharInfo.Life[1] = 10000;
    for (int point = 1; point <= 10; ++point)
    {
        // Side Spin Attack drains a share of the maximum life from a monster above half of it, bosses included.
        auto boss = Monster(1300 + point, 10000);
        boss->smCharInfo.wPlayClass[0] = 1;
        rsSkillHitEffect(pikeman.get(), boss.get(), SkillCode(SKILL_PLAY_SIDE_SPIN_ATTACK, point), boss->smCharInfo.Life[0]);
        Require(boss->smCharInfo.Life[0] == 10000 - 10000 * SkillLevels<SKILL_SIDE_SPIN_ATTACK, SkillColumn::LifeAbsorb>()[point - 1] / 100,
            "Side Spin Attack drain mismatch");
    }
    auto wounded = Monster(1400, 10000);
    wounded->smCharInfo.Life[0] = 5000;
    rsSkillHitEffect(pikeman.get(), wounded.get(), SkillCode(SKILL_PLAY_SIDE_SPIN_ATTACK, 10), 5000);
    Require(wounded->smCharInfo.Life[0] == 5000, "Side Spin Attack drained a monster at half of its life");
    // The gate reads the life before the hit: a monster above half before it is still drained.
    auto struck = Monster(1402, 10000);
    struck->smCharInfo.Life[0] = 4700;
    rsSkillHitEffect(pikeman.get(), struck.get(), SkillCode(SKILL_PLAY_SIDE_SPIN_ATTACK, 10), 5500);
    Require(struck->smCharInfo.Life[0] == 4700 - 10000 * SkillLevels<SKILL_SIDE_SPIN_ATTACK, SkillColumn::LifeAbsorb>()[9] / 100, "Side Spin Attack read the life after the hit");
    auto undead = Monster(1401, 10000);
    undead->smCharInfo.Brood = smCHAR_MONSTER_UNDEAD;
    rsSkillHitEffect(pikeman.get(), undead.get(), SkillCode(SKILL_PLAY_SIDE_SPIN_ATTACK, 10), undead->smCharInfo.Life[0]);
    Require(undead->smCharInfo.Life[0] == 10000, "Side Spin Attack drained the undead");
}

// Monsters without life: the hold is checked without a loaded motion table.
void TestPowerDashStun()
{
    auto fighter = Player(JOBCODE_FIGHTER, 90);
    for (int point = 1; point <= 10; ++point)
    {
        auto monster = Monster(900 + point, 0);
        rsSkillHitEffect(fighter.get(), monster.get(), SkillCode(SKILL_PLAY_POWER_DASH, point), monster->smCharInfo.Life[0]);
        Require(monster->PlayStopCount == SkillLevels<SKILL_POWER_DASH, SkillColumn::Time>()[point - 1] << 4, "Power Dash hold mismatch");
    }
    auto boss = Monster(950, 0);
    boss->smCharInfo.wPlayClass[0] = 1;
    rsSkillHitEffect(fighter.get(), boss.get(), SkillCode(SKILL_PLAY_POWER_DASH, 10), boss->smCharInfo.Life[0]);
    Require(boss->PlayStopCount == 0, "A boss was stunned by Power Dash");
    auto knight = Player(JOBCODE_KNIGHT, 90);
    auto monster = Monster(960, 0);
    rsSkillHitEffect(knight.get(), monster.get(), SkillCode(SKILL_PLAY_POWER_DASH, 10), monster->smCharInfo.Life[0]);
    Require(monster->PlayStopCount == 0, "Another class stunned with Power Dash");
}

void TestAreas()
{
    auto mechanician = Player(JOBCODE_MECHANICIAN, 90);
    auto fighter = Player(JOBCODE_FIGHTER, 90);
    for (int point = 1; point <= 10; ++point)
    {
        // Land Mining: its rate on the mine roll, plus the attack damage (100), on at most MaxHits targets.
        const int* mine = SkillLevelRanges<SKILL_LAND_MINING, SkillColumn::Damage>()[point - 1].data();
        const int rate = SkillLevels<SKILL_LAND_MINING, SkillColumn::Rate>()[point - 1];
        RangeHit mining(SKILL_PLAY_LAND_MINING, point, SkillLevels<SKILL_LAND_MINING, SkillColumn::MaxHits>()[point - 1]);
        Require(rsSetSkillRangeAttack(mechanician.get(), nullptr, &mining.attack, &mining.area, &mining.packet) &&
            mining.area.AttackSize == SkillLevels<SKILL_LAND_MINING, SkillColumn::Range>()[point - 1] && mining.area.AttackState == 0 &&
            mining.area.Power >= mine[0] + mine[0] * rate / 100 + 100 && mining.area.Power <= mine[1] + mine[1] * rate / 100 + 100,
            "Land Mining damage mismatch");
        RangeHit crowded(SKILL_PLAY_LAND_MINING, point, SkillLevels<SKILL_LAND_MINING, SkillColumn::MaxHits>()[point - 1] + 1);
        Require(!rsSetSkillRangeAttack(mechanician.get(), nullptr, &crowded.attack, &crowded.area, &crowded.packet),
            "Land Mining hit more than its maximum");

        // Mortal Blow: the main target's roll raised by its rate, a flat roll on up to MaxHits+1 targets.
        const int* blow = SkillLevelRanges<SKILL_MORTAL_BLOW, SkillColumn::AreaDamage>()[point - 1].data();
        RangeHit mortal(SKILL_PLAY_MORTAL_BLOW, point, SkillLevels<SKILL_MORTAL_BLOW, SkillColumn::MaxHits>()[point - 1] + 1);
        Require(rsSetSkillRangeAttack(fighter.get(), nullptr, &mortal.attack, &mortal.area, &mortal.packet) &&
            mortal.attack.Power == 100 + 100 * SkillLevels<SKILL_MORTAL_BLOW, SkillColumn::Damage>()[point - 1] / 100 &&
            mortal.area.AttackSize == SkillLevels<SKILL_MORTAL_BLOW, SkillColumn::Range>()[point - 1] && mortal.area.AttackState == 0 &&
            mortal.area.Power >= blow[0] && mortal.area.Power <= blow[1], "Mortal Blow damage mismatch");
        RangeHit beyond(SKILL_PLAY_MORTAL_BLOW, point, SkillLevels<SKILL_MORTAL_BLOW, SkillColumn::MaxHits>()[point - 1] + 2);
        Require(!rsSetSkillRangeAttack(fighter.get(), nullptr, &beyond.attack, &beyond.area, &beyond.packet),
            "Mortal Blow hit more than its maximum");

        // Final Spear: a flat roll on up to six monsters.
        auto pikeman = Player(JOBCODE_PIKEMAN, 90);
        RangeHit spear(SKILL_PLAY_FINAL_SPEAR, point, 6);
        Require(rsSetSkillRangeAttack(pikeman.get(), nullptr, &spear.attack, &spear.area, &spear.packet) &&
            spear.area.AttackSize == SkillLevels<SKILL_FINAL_SPEAR, SkillColumn::Range>()[point - 1] && spear.area.AttackState == 0 &&
            spear.area.Power >= SkillLevelRanges<SKILL_FINAL_SPEAR, SkillColumn::Damage>()[point - 1][0] && spear.area.Power <= SkillLevelRanges<SKILL_FINAL_SPEAR, SkillColumn::Damage>()[point - 1][1],
            "Final Spear damage mismatch");
        RangeHit seven(SKILL_PLAY_FINAL_SPEAR, point, 7);
        Require(!rsSetSkillRangeAttack(pikeman.get(), nullptr, &seven.attack, &seven.area, &seven.packet),
            "Final Spear hit more than six");

        // Nature Splash and Circle Trap: the attack roll raised by their rate.
        auto archer = Player(JOBCODE_ARCHER, 90);
        RangeHit splash(SKILL_PLAY_NATURE_SPLASH, point, 3);
        Require(rsSetSkillRangeAttack(archer.get(), nullptr, &splash.attack, &splash.area, &splash.packet) &&
            splash.area.AttackSize == SkillLevels<SKILL_NATURE_SPLASH, SkillColumn::Range>()[point - 1] &&
            splash.area.Power == 100 + 100 * SkillLevels<SKILL_NATURE_SPLASH, SkillColumn::Damage>()[point - 1] / 100, "Nature Splash damage mismatch");
        RangeHit trap(SKILL_PLAY_CIRCLE_TRAP, point, 3);
        Require(rsSetSkillRangeAttack(archer.get(), nullptr, &trap.attack, &trap.area, &trap.packet) &&
            trap.area.AttackSize == SkillLevels<SKILL_CIRCLE_TRAP, SkillColumn::Range>()[point - 1] &&
            trap.area.Power == 100 + 100 * SkillLevels<SKILL_CIRCLE_TRAP, SkillColumn::Damage>()[point - 1] / 100, "Circle Trap damage mismatch");

        // Crescent Moon and Galaxy Coup: the attack roll raised by their rate around the target.
        auto knight = Player(JOBCODE_KNIGHT, 90);
        RangeHit moon(SKILL_PLAY_CRESCENT_MOON, point, 3);
        Require(rsSetSkillRangeAttack(knight.get(), nullptr, &moon.attack, &moon.area, &moon.packet) &&
            moon.area.AttackSize == SkillLevels<SKILL_CRESCENT_MOON, SkillColumn::Range>()[point - 1] &&
            moon.area.Power == 100 + 100 * SkillLevels<SKILL_CRESCENT_MOON, SkillColumn::Damage>()[point - 1] / 100, "Crescent Moon damage mismatch");
        auto atalanta = Player(JOBCODE_ATALANTA, 90);
        RangeHit coup(SKILL_PLAY_GALAXY_COUP, point, 3);
        Require(rsSetSkillRangeAttack(atalanta.get(), nullptr, &coup.attack, &coup.area, &coup.packet) &&
            coup.area.AttackSize == SkillLevels<SKILL_GALAXY_COUP, SkillColumn::Range>()[point - 1] &&
            coup.area.Power == 100 + 100 * SkillLevels<SKILL_GALAXY_COUP, SkillColumn::Damage>()[point - 1] / 100, "Galaxy Coup damage mismatch");
        RangeHit foreign(SKILL_PLAY_GALAXY_COUP, point, 3);
        Require(!rsSetSkillRangeAttack(knight.get(), nullptr, &foreign.attack, &foreign.area, &foreign.packet),
            "Another class used Galaxy Coup");

        // Cyclone Strike shares the rule and keeps its own tables.
        const int* cyclone = SkillLevelRanges<SKILL_CYCLONE_STRIKE, SkillColumn::AreaDamage>()[point - 1].data();
        RangeHit strike(SKILL_PLAY_CYCLONE_STRIKE, point, SkillLevels<SKILL_CYCLONE_STRIKE, SkillColumn::AttackNum>()[point - 1] + 1);
        Require(rsSetSkillRangeAttack(fighter.get(), nullptr, &strike.attack, &strike.area, &strike.packet) &&
            strike.attack.Power == 100 + 100 * SkillLevels<SKILL_CYCLONE_STRIKE, SkillColumn::DamagePercent>()[point - 1] / 100 &&
            strike.area.AttackSize == SkillLevels<SKILL_CYCLONE_STRIKE, SkillColumn::Area>()[point - 1] &&
            strike.area.Power >= cyclone[0] && strike.area.Power <= cyclone[1], "Cyclone Strike changed");
    }
}

void TestPowerEnhancement()
{
    auto monster = Monster(1000);
    for (int point = 1; point <= 10; ++point)
    {
        const int percent = SkillLevels<SKILL_POWER_ENHANCEMENT, SkillColumn::Damage>()[point - 1];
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
        Require(smash.attack.Power == raised + raised * SkillLevels<SKILL_ROLLING_SMASH, SkillColumn::Damage>()[point - 1] / 100, "Power Enhancement on a skill hit");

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

void TestAmplified()
{
    auto monster = Monster(1500);
    for (int point = 1; point <= 10; ++point)
    {
        auto pikeman = Player(JOBCODE_PIKEMAN, 90);
        pikeman->dwSkill_Amplified_Time = dwPlayServTime + 60000;
        pikeman->dwSkill_Amplified_Param = point - 1;
        SingleHit reaper(SKILL_PLAY_DANCING_REAPER, point, 1000);
        reaper.packet.Power[0] = 1000;
        reaper.packet.Power[1] = 1000;
        rsSetSkillAttack(pikeman.get(), monster.get(), &reaper.attack, &reaper.packet);
        const int raised = 1000 + 1000 * SkillLevels<SKILL_AMPLIFIED, SkillColumn::Damage>()[point - 1] / 100;
        Require(reaper.attack.Power == raised + raised * SkillLevels<SKILL_DANCING_REAPER, SkillColumn::Damage>()[point - 1] / 100, "Amplified on a skill hit");
        // A normal attack is raised in rsSetSkillPlus; a skill hit only at rsSetSkillAttack's head.
        SingleHit normal(0, 1, 0);
        normal.packet.SkillCode = 0;
        normal.packet.Power[0] = 1000;
        normal.packet.Power[1] = 1000;
        rsSetSkillPlus(pikeman.get(), monster.get(), &normal.attack, &normal.packet);
        Require(normal.attack.Power == raised, "Amplified on a normal attack");
        rsSetSkillPlus(pikeman.get(), monster.get(), &reaper.attack, &reaper.packet);
        Require(reaper.packet.Power[1] == raised, "Amplified raised a skill hit twice");
        int taken = 100;
        Require(rsAbsorbByBuff(pikeman->dwSkill_Amplified_Time, pikeman->dwSkill_Amplified_Param, SkillLevels<SKILL_AMPLIFIED, SkillColumn::Absorb>().data(), taken) &&
            taken == 100 - SkillLevels<SKILL_AMPLIFIED, SkillColumn::Absorb>()[point - 1], "Amplified damage taken");
    }
}

// Holy Benedic and Talaria on the caster, on another player, through the party, and Talaria's end.
void TestPlayerBuffs()
{
    Require(Server_AllocMemory(), "server memory");
    struct Free { ~Free() { Server_RemoveMemory(); } } free;
    ZeroMemory(rsPlayInfo, sizeof(rsPLAYINFO) * CONNECTMAX);
    auto socket = std::make_unique<smWINSOCK>();
    std::memset(static_cast<void*>(socket.get()), 0, sizeof(smWINSOCK));
    auto seat = [&](int index, int job, int level) {
        rsPLAYINFO* player = &rsPlayInfo[index];
        player->lpsmSock = socket.get();
        player->dwObjectSerial = 0x7000 + index;
        player->smCharInfo.JOB_CODE = job;
        player->smCharInfo.Level = level;
        std::fill(std::begin(player->bSkillPoint), std::end(player->bSkillPoint), BYTE(SKILL_POINT_MAX));
        return player;
    };
    rsPLAYINFO* knight = seat(1, JOBCODE_KNIGHT, 90);
    rsPLAYINFO* atalanta = seat(2, JOBCODE_ATALANTA, 90);
    rsPLAYINFO* friendly = seat(3, JOBCODE_PRIESTESS, 90);
    rsPLAYINFO* novice = seat(4, JOBCODE_KNIGHT, 70);
    auto cast = [](rsPLAYINFO* caster, int play, int point, DWORD target) {
        smTRANS_COMMAND command{};
        command.size = sizeof(smTRANS_COMMAND);
        command.WParam = play | (point << 8);
        command.SParam = static_cast<int>(target);
        rsRecvProcessSkill(caster, &command);
    };

    cast(knight, SKILL_PLAY_HOLY_BENEDIC, 10, 0);
    Require(knight->dwSkill_HolyBenedic_Time == dwPlayServTime + SkillLevels<SKILL_HOLY_BENEDIC, SkillColumn::Time>()[9] * 1000 &&
        knight->dwSkill_HolyBenedic_Param == static_cast<DWORD>(SkillLevels<SKILL_HOLY_BENEDIC, SkillColumn::Undead>()[9]), "Holy Benedic on the caster");
    cast(knight, SKILL_PLAY_HOLY_BENEDIC, 4, friendly->dwObjectSerial);
    Require(friendly->dwSkill_HolyBenedic_Param == static_cast<DWORD>(SkillLevels<SKILL_HOLY_BENEDIC, SkillColumn::Undead>()[3]), "Holy Benedic on another player");
    cast(knight, SKILL_PLAY_HOLY_BENEDIC, 10, friendly->dwObjectSerial);
    Require(friendly->dwSkill_HolyBenedic_Param == static_cast<DWORD>(SkillLevels<SKILL_HOLY_BENEDIC, SkillColumn::Undead>()[3]), "A running Holy Benedic was refreshed");
    cast(novice, SKILL_PLAY_HOLY_BENEDIC, 10, 0);
    Require(!novice->dwSkill_HolyBenedic_Time, "Holy Benedic below tier 5's level");
    cast(atalanta, SKILL_PLAY_HOLY_BENEDIC, 10, 0);
    Require(!atalanta->dwSkill_HolyBenedic_Time, "Another class used Holy Benedic");

    TRANS_PARTY_SKILL party{};
    party.dwSkillCode = SKILL_PLAY_HOLY_BENEDIC;
    party.Point = 6;
    party.PartyCount = 2;
    party.dwPartyUser[0] = knight->dwObjectSerial;
    party.dwPartyUser[1] = atalanta->dwObjectSerial;
    Require(rsProcessSkillPartyUser(atalanta, &party) && atalanta->dwSkill_HolyBenedic_Param == static_cast<DWORD>(SkillLevels<SKILL_HOLY_BENEDIC, SkillColumn::Undead>()[5]),
        "Holy Benedic on a party member");
    Require(!rsProcessSkillPartyUser(friendly, &party) && friendly->dwSkill_HolyBenedic_Param == static_cast<DWORD>(SkillLevels<SKILL_HOLY_BENEDIC, SkillColumn::Undead>()[3]),
        "A party member's running Holy Benedic was refreshed");

    cast(atalanta, SKILL_PLAY_TALARIA, 7, 0);
    Require(atalanta->dwSkill_Talaria_Time == dwPlayServTime + SkillLevels<SKILL_TALARIA, SkillColumn::Time>()[6] * 1000 && atalanta->dwSkill_Talaria_Param == 7,
        "Talaria on the caster");
    cast(atalanta, SKILL_PLAY_TALARIA, 2, knight->dwObjectSerial);
    Require(knight->dwSkill_Talaria_Param == 2, "Talaria on another player");
    cast(knight, SKILL_PLAY_TALARIA, 10, 0);
    Require(knight->dwSkill_Talaria_Param == 2, "Another class used Talaria");
    rsUpdateTalaria();
    Require(atalanta->dwSkill_Talaria_Time && knight->dwSkill_Talaria_Time, "Talaria ended early");
    dwPlayServTime += SkillLevels<SKILL_TALARIA, SkillColumn::Time>()[6] * 1000;
    rsUpdateTalaria();
    Require(!atalanta->dwSkill_Talaria_Time && !atalanta->dwSkill_Talaria_Param && !knight->dwSkill_Talaria_Time,
        "Talaria did not end");

    // Summon Ramiel and Blessing Krishna on the Priestess; Krishna takes a flat part of a player's hit.
    cast(friendly, SKILL_PLAY_SUMMON_RAMIEL, 5, 0);
    cast(friendly, SKILL_PLAY_BLESSING_KRISHNA, 8, 0);
    Require(friendly->dwSkill_SummonRamiel_Time == dwPlayServTime + SkillLevels<SKILL_SUMMON_RAMIEL, SkillColumn::Time>()[4] * 1000 && friendly->dwSkill_SummonRamiel_Param == 4 &&
        friendly->dwSkill_BlessingKrishna_Time == dwPlayServTime + SkillLevels<SKILL_BLESSING_KRISHNA, SkillColumn::Time>()[7] * 1000 &&
        friendly->dwSkill_BlessingKrishna_Param == 7, "Summon Ramiel or Blessing Krishna on the caster");
    int taken = 100;
    Require(rsAbsorbByBuff(friendly->dwSkill_BlessingKrishna_Time, friendly->dwSkill_BlessingKrishna_Param, SkillLevels<SKILL_BLESSING_KRISHNA, SkillColumn::Absorb>().data(), taken) &&
        taken == 100 - SkillLevels<SKILL_BLESSING_KRISHNA, SkillColumn::Absorb>()[7], "Blessing Krishna damage taken");
    cast(knight, SKILL_PLAY_BLESSING_KRISHNA, 10, 0);
    Require(!knight->dwSkill_BlessingKrishna_Time, "Another class used Blessing Krishna");

    // Third Anima: on the caster with the bonus of the Spirit Elemental level the server holds (a client's EParam is
    // ignored), on a Magician, Priestess or Shaman with none running; it and Spirit Elemental end each other.
    rsPLAYINFO* magician = seat(5, JOBCODE_MAGICIAN, 90);
    rsPLAYINFO* shaman = seat(6, JOBCODE_SHAMAN, 90);
    magician->bSkillPoint[SKILL_SLOTS_PER_TIER * 2 + 3 - 1] = 3;
    auto anima = [&](rsPLAYINFO* caster, int point, DWORD target, int spirit) {
        smTRANS_COMMAND command{};
        command.size = sizeof(smTRANS_COMMAND);
        command.WParam = SKILL_PLAY_THIRD_ANIMA | (point << 8);
        command.SParam = static_cast<int>(target);
        command.EParam = spirit;
        rsRecvProcessSkill(caster, &command);
    };
    magician->dwSkill_SpiritElemental_Time = dwPlayServTime + 60000;
    magician->dwSkill_SpiritElemental_Param = 20;
    anima(magician, 4, 0, 10);
    Require(magician->dwSkill_ThirdAnima_Time == dwPlayServTime + SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::Time>()[3] * 1000 &&
        magician->dwSkill_ThirdAnima_Param == static_cast<DWORD>(SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::Damage>()[3] + SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::SpiritBonus>()[2]) &&
        !magician->dwSkill_SpiritElemental_Time, "Third Anima on the caster");
    anima(magician, 2, shaman->dwObjectSerial, 0);
    Require(shaman->dwSkill_ThirdAnima_Param == static_cast<DWORD>(SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::Damage>()[1] + SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::SpiritBonus>()[2]),
        "Third Anima on a Shaman");
    anima(magician, 10, shaman->dwObjectSerial, 0);
    Require(shaman->dwSkill_ThirdAnima_Param == static_cast<DWORD>(SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::Damage>()[1] + SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::SpiritBonus>()[2]),
        "A running Third Anima was refreshed");
    anima(magician, 10, knight->dwObjectSerial, 0);
    Require(!knight->dwSkill_ThirdAnima_Time, "Third Anima on a Knight");
    anima(shaman, 10, 0, 0);
    Require(shaman->dwSkill_ThirdAnima_Param == static_cast<DWORD>(SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::Damage>()[1] + SkillLevels<SKILL_THIRD_ANIMA, SkillColumn::SpiritBonus>()[2]),
        "Another class used Third Anima");
    smTRANS_COMMAND elemental{};
    elemental.size = sizeof(smTRANS_COMMAND);
    elemental.WParam = SKILL_PLAY_SPIRIT_ELEMENTAL | (5 << 8);
    rsRecvProcessSkill(magician, &elemental);
    Require(magician->dwSkill_SpiritElemental_Time && !magician->dwSkill_ThirdAnima_Time && !magician->dwSkill_ThirdAnima_Param,
        "Spirit Elemental did not end Third Anima");
}

// The spell roll's bounds (Spirit 0) for a level-90 caster with a weapon of 100, raised by a boost (%).
bool InSpellBounds(int power, const SPELL_DAMAGE& spell, int boost)
{
    int bound[2];
    for (int i = 0; i < 2; ++i)
        bound[i] = spell.Base[i] + spell.Base[i] * boost / 100 + 90 * spell.LevelPercent / 100 + spell.WeaponMultiplier[i] * 100;
    return power >= bound[0] && power <= bound[1];
}

void TestPriestessMagicianSpells()
{
    auto priestess = Player(JOBCODE_PRIESTESS, 90);
    auto magician = Player(JOBCODE_MAGICIAN, 90);
    auto monster = Monster(1600);
    for (int point = 1; point <= 10; ++point)
    {
        RangeHit impact(SKILL_PLAY_SPIRIT_IMPACT, point, 3);
        Require(rsSetSkillRangeAttack(priestess.get(), nullptr, &impact.attack, &impact.area, &impact.packet) &&
            impact.area.AttackSize == SkillLevels<SKILL_SPIRIT_IMPACT, SkillColumn::Range>()[point - 1] && impact.area.AttackState == 0 &&
            InSpellBounds(impact.area.Power, SkillLevelSpells<SKILL_SPIRIT_IMPACT, SkillColumn::Damage>()[point - 1], 0), "Spirit Impact damage mismatch");
        RangeHit silraphim(SKILL_PLAY_SILRAPHIM, point, 3);
        Require(rsSetSkillRangeAttack(magician.get(), nullptr, &silraphim.attack, &silraphim.area, &silraphim.packet) &&
            silraphim.area.AttackSize == SkillLevels<SKILL_SILRAPHIM, SkillColumn::Range>()[point - 1] &&
            InSpellBounds(silraphim.area.Power, SkillLevelSpells<SKILL_SILRAPHIM, SkillColumn::Damage>()[point - 1], 0), "Silraphim damage mismatch");
        RangeHit foreign(SKILL_PLAY_SILRAPHIM, point, 3);
        Require(!rsSetSkillRangeAttack(priestess.get(), nullptr, &foreign.attack, &foreign.area, &foreign.packet),
            "Another class used Silraphim");

        // Piercing Ice and Prima Ignis: the table roll plus the attack damage raised by their rate, no critical.
        struct Strike { int play; const int* damage; int rate; rsPLAYINFO* owner; rsPLAYINFO* other; };
        const Strike strikes[] = {
            {SKILL_PLAY_PIERCING_ICE, SkillLevelRanges<SKILL_PIERCING_ICE, SkillColumn::Damage>()[point - 1].data(), SkillLevels<SKILL_PIERCING_ICE, SkillColumn::Percent>()[point - 1], priestess.get(), magician.get()},
            {SKILL_PLAY_PRIMA_IGNIS, SkillLevelRanges<SKILL_PRIMA_IGNIS, SkillColumn::Damage>()[point - 1].data(), SkillLevels<SKILL_PRIMA_IGNIS, SkillColumn::Percent>()[point - 1], magician.get(), priestess.get()},
        };
        for (const auto& strike : strikes)
        {
            SingleHit hit(strike.play, point, 0);
            hit.packet.Power[0] = hit.packet.Power[1] = 100;
            hit.packet.Critical[0] = 50;
            const int raised = 100 + 100 * strike.rate / 100;
            Require(rsSetSkillAttack(strike.owner, monster.get(), &hit.attack, &hit.packet) && hit.packet.Critical[0] == 0 &&
                hit.attack.Power >= strike.damage[0] + raised && hit.attack.Power <= strike.damage[1] + raised,
                "Piercing Ice or Prima Ignis damage mismatch");
            SingleHit other(strike.play, point, 0);
            Require(!rsSetSkillAttack(strike.other, monster.get(), &other.attack, &other.packet), "Another class used a tier-5 spell");
        }

        // Summon Ramiel's hit only while it is out.
        SingleHit angel(SKILL_PLAY_SUMMON_RAMIEL, 1, 0);
        Require(!rsSetSkillAttack(priestess.get(), monster.get(), &angel.attack, &angel.packet), "Ramiel hit without being summoned");
        priestess->dwSkill_SummonRamiel_Time = dwPlayServTime + 60000;
        priestess->dwSkill_SummonRamiel_Param = point - 1;
        Require(rsSetSkillAttack(priestess.get(), monster.get(), &angel.attack, &angel.packet) &&
            angel.attack.Power >= SkillLevelRanges<SKILL_SUMMON_RAMIEL, SkillColumn::Damage>()[point - 1][0] && angel.attack.Power <= SkillLevelRanges<SKILL_SUMMON_RAMIEL, SkillColumn::Damage>()[point - 1][1],
            "Ramiel damage mismatch");
        priestess->dwSkill_SummonRamiel_Time = 0;
    }

    // Spirit Elemental, then Third Anima, raise a spell's base; an ended one is cleared.
    magician->dwSkill_ThirdAnima_Time = dwPlayServTime + 60000;
    magician->dwSkill_ThirdAnima_Param = 60;
    RangeHit boosted(SKILL_PLAY_SILRAPHIM, 10, 3);
    Require(rsSetSkillRangeAttack(magician.get(), nullptr, &boosted.attack, &boosted.area, &boosted.packet) &&
        InSpellBounds(boosted.area.Power, SkillLevelSpells<SKILL_SILRAPHIM, SkillColumn::Damage>()[9], 60), "Third Anima on Silraphim");
    magician->dwSkill_SpiritElemental_Time = dwPlayServTime + 60000;
    magician->dwSkill_SpiritElemental_Param = 20;
    int low = 1000, high = 2000;
    rsSpellBoost(magician.get(), low, high);
    Require(low == 1920 && high == 3840, "Spirit Elemental and Third Anima together");
    magician->dwSkill_SpiritElemental_Time = dwPlayServTime;
    low = 1000;
    high = 2000;
    rsSpellBoost(magician.get(), low, high);
    Require(low == 1600 && high == 3200 && !magician->dwSkill_SpiritElemental_Time && !magician->dwSkill_SpiritElemental_Param,
        "An ended Spirit Elemental still boosted");
}

void TestVisTenus()
{
    for (int point = 1; point <= 10; ++point)
    {
        auto magician = Player(JOBCODE_MAGICIAN, 90);
        auto monster = Monster(1700 + point, 10000);
        monster->smCharInfo.dwCharSoundCode = 0x1000;
        monster->smCharInfo.Attack_Damage[0] = 100;
        monster->smCharInfo.Attack_Damage[1] = 200;
        monster->smMonsterInfo.SkillDamage[0] = 300;
        monster->smMonsterInfo.SkillDamage[1] = 400;
        rsSkillHitEffect(magician.get(), monster.get(), SkillCode(SKILL_PLAY_VIS_TENUS, point), 10000);
        const int cut = 10000 * SkillLevels<SKILL_VIS_TENUS, SkillColumn::Life>()[point - 1] / 100;
        const int rate = SkillLevels<SKILL_VIS_TENUS, SkillColumn::Damage>()[point - 1];
        Require(monster->smCharInfo.Life[1] == 10000 - cut && monster->smCharInfo.Life[0] == 10000 - cut &&
            monster->smCharInfo.Attack_Damage[0] == 100 - 100 * rate / 100 && monster->smCharInfo.Attack_Damage[1] == 200 - 200 * rate / 100 &&
            monster->smMonsterInfo.SkillDamage[0] == 300 - 300 * rate / 100 && monster->smMonsterInfo.SkillDamage[1] == 400 - 400 * rate / 100 &&
            monster->dwVisTenusTime == dwPlayServTime + SkillLevels<SKILL_VIS_TENUS, SkillColumn::Time>()[point - 1] * 1000 &&
            magician->dwSkill_VisTenus_Time == monster->dwVisTenusTime, "Vis Tenus mismatch");

        // One at a time per caster, and never twice on a monster.
        auto second = Monster(1750 + point, 10000);
        second->smCharInfo.dwCharSoundCode = 0x1000;
        rsSkillHitEffect(magician.get(), second.get(), SkillCode(SKILL_PLAY_VIS_TENUS, point), 10000);
        Require(second->smCharInfo.Life[1] == 10000 && !second->dwVisTenusTime, "A caster's second Vis Tenus while one runs");
        auto another = Player(JOBCODE_MAGICIAN, 90);
        rsSkillHitEffect(another.get(), monster.get(), SkillCode(SKILL_PLAY_VIS_TENUS, point), monster->smCharInfo.Life[0]);
        Require(monster->smCharInfo.Life[1] == 10000 - cut && !another->dwSkill_VisTenus_Time, "Vis Tenus stacked on a monster");

        rsUpdateVisTenus(monster.get());
        Require(monster->dwVisTenusTime, "Vis Tenus ended early");
        const DWORD now = dwPlayServTime;
        dwPlayServTime = monster->dwVisTenusTime;
        rsUpdateVisTenus(monster.get());
        dwPlayServTime = now;
        Require(!monster->dwVisTenusTime && monster->smCharInfo.Life[1] == 10000 && monster->smCharInfo.Life[0] == 10000 &&
            monster->smCharInfo.Attack_Damage[0] == 100 && monster->smCharInfo.Attack_Damage[1] == 200 &&
            monster->smMonsterInfo.SkillDamage[0] == 300 && monster->smMonsterInfo.SkillDamage[1] == 400, "Vis Tenus did not give back");
    }
    auto priestess = Player(JOBCODE_PRIESTESS, 90);
    auto monster = Monster(1800, 10000);
    monster->smCharInfo.dwCharSoundCode = 0x1000;
    rsSkillHitEffect(priestess.get(), monster.get(), SkillCode(SKILL_PLAY_VIS_TENUS, 10), 10000);
    Require(!monster->dwVisTenusTime && monster->smCharInfo.Life[1] == 10000, "Another class used Vis Tenus");
    auto boss = Monster(1801, 10000);
    boss->smCharInfo.dwCharSoundCode = 0x1000;
    boss->smCharInfo.wPlayClass[0] = 1;
    rsSkillHitEffect(Player(JOBCODE_MAGICIAN, 90).get(), boss.get(), SkillCode(SKILL_PLAY_VIS_TENUS, 10), 10000);
    Require(!boss->dwVisTenusTime && boss->smCharInfo.Life[1] == 10000, "Vis Tenus shrank a boss");
    // The ePT client's refusals hold on the server: the castle door, Fury, and a monster without a sound code.
    for (const DWORD sound : {0x5010u, 0x1310u, 0u})
    {
        auto refused = Monster(1802, 10000);
        refused->smCharInfo.dwCharSoundCode = sound;
        rsSkillHitEffect(Player(JOBCODE_MAGICIAN, 90).get(), refused.get(), SkillCode(SKILL_PLAY_VIS_TENUS, 10), 10000);
        Require(!refused->dwVisTenusTime && refused->smCharInfo.Life[1] == 10000, "Vis Tenus shrank a refused monster");
    }

    // With War Cry each gives back what it took, whichever ends first.
    auto both = Monster(1803, 10000);
    both->smCharInfo.dwCharSoundCode = 0x1000;
    both->smCharInfo.Attack_Damage[0] = 1000;
    both->smCharInfo.Attack_Damage[1] = 1000;
    rsSkillHitEffect(Player(JOBCODE_MAGICIAN, 90).get(), both.get(), SkillCode(SKILL_PLAY_VIS_TENUS, 1), 10000);
    rsApplyWarCry(both.get(), 9);
    const DWORD now = dwPlayServTime;
    dwPlayServTime = both->dwVisTenusTime;
    rsUpdateVisTenus(both.get());
    Require(both->dwWarCryTime && both->smCharInfo.Attack_Damage[0] < 1000, "War Cry ended with Vis Tenus");
    dwPlayServTime = both->dwWarCryTime;
    rsUpdateWarCry(both.get());
    dwPlayServTime = now;
    Require(both->smCharInfo.Attack_Damage[0] == 1000 && both->smCharInfo.Attack_Damage[1] == 1000,
        "Vis Tenus and War Cry left the damage changed");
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
        Require(hit.attack.Power == 1000 + SkillLevels<SKILL_BLOODY_BERSERKER, SkillColumn::Damage>()[point - 1], "Bloody Berserker flat damage");
        int taken = 100;
        Require(rsAbsorbByBuff(fighter->dwSkill_BloodyBerserker_Time, fighter->dwSkill_BloodyBerserker_Param,
            SkillLevels<SKILL_BLOODY_BERSERKER, SkillColumn::Absorb>().data(), taken) && taken == 100 - SkillLevels<SKILL_BLOODY_BERSERKER, SkillColumn::Absorb>()[point - 1], "Bloody Berserker damage taken");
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
    TestStunsAndDrain();
    TestPowerEnhancement();
    TestAmplified();
    TestBloodyBerserker();
    TestPriestessMagicianSpells();
    TestVisTenus();
    TestPlayerBuffs();
    std::cout << "Original classes' tier 5: tiers, strikes, stun, areas, spells, Vis Tenus and buffs checked on the server.\n";
    return 0;
}
