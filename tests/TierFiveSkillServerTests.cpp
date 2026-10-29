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
        {SKILL_PLAY_ROLLING_SMASH, Rolling_Smash_Damage, mechanician.get(), fighter.get()},
        {SKILL_PLAY_DOWN_HIT, Down_Hit_Damage, fighter.get(), mechanician.get()},
        {SKILL_PLAY_POWER_DASH, Power_Dash_Damage, fighter.get(), mechanician.get()},
        {SKILL_PLAY_DANCING_REAPER, Dancing_Reaper_Damage, pikeman.get(), archer.get()},
        {SKILL_PLAY_SIDE_SPIN_ATTACK, Side_Spin_Attack_Damage, pikeman.get(), archer.get()},
        {SKILL_PLAY_EVADE_SHOT, Evade_Shot_Damage, archer.get(), pikeman.get()},
        {SKILL_PLAY_THUNDER_ROOP, Thunder_Roop_Damage, archer.get(), pikeman.get()},
        {SKILL_PLAY_SOUL_BREAKER, Soul_Breaker_Damage, knight.get(), atalanta.get()},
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
        const int raised = 1000 + 1000 * Saint_Blade_Damage[point - 1] / 100;
        Require(blade.attack.Power == raised + raised * Saint_Blade_Undead[point - 1] / 100, "Saint Blade undead bonus");
        SingleHit fear(SKILL_PLAY_SNIPPY_FEAR, point, 1000);
        fear.packet.Critical[0] = 40;
        Require(rsSetSkillAttack(atalanta.get(), monster.get(), &fear.attack, &fear.packet) &&
            fear.attack.Power == 1000 + 1000 * Snippy_Fear_Damage[point - 1] / 100 &&
            fear.packet.Critical[0] == 40 + 40 * Snippy_Fear_Critical[point - 1] / 100, "Snippy Fear mismatch");
        SingleHit other(SKILL_PLAY_SNIPPY_FEAR, point, 1000);
        Require(!rsSetSkillAttack(knight.get(), monster.get(), &other.attack, &other.packet), "Another class used Snippy Fear");
    }

    // Thunder Roop takes 30% more from normal monsters.
    monster->smCharInfo.Brood = smCHAR_MONSTER_NORMAL;
    SingleHit roop(SKILL_PLAY_THUNDER_ROOP, 10, 1000);
    rsSetSkillAttack(archer.get(), monster.get(), &roop.attack, &roop.packet);
    const int boosted = 1000 + 1000 * Thunder_Roop_Damage[9] / 100;
    Require(roop.attack.Power == boosted + boosted * 30 / 100, "Thunder Roop bonus on normal monsters");
}

void TestStunsAndDrain()
{
    auto archer = Player(JOBCODE_ARCHER, 90);
    for (int point = 1; point <= 10; ++point)
    {
        auto monster = Monster(1200 + point, 0);
        rsSkillHitEffect(archer.get(), monster.get(), SkillCode(SKILL_PLAY_EVADE_SHOT, point), monster->smCharInfo.Life[0]);
        Require(monster->PlayStopCount == Evade_Shot_Time[point - 1] << 4, "Evade Shot hold mismatch");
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
        Require(boss->smCharInfo.Life[0] == 10000 - 10000 * Side_Spin_Attack_LifeAbsorb[point - 1] / 100,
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
    Require(struck->smCharInfo.Life[0] == 4700 - 10000 * Side_Spin_Attack_LifeAbsorb[9] / 100, "Side Spin Attack read the life after the hit");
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
        Require(monster->PlayStopCount == Power_Dash_Time[point - 1] << 4, "Power Dash hold mismatch");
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

        // Final Spear: a flat roll on up to six monsters.
        auto pikeman = Player(JOBCODE_PIKEMAN, 90);
        RangeHit spear(SKILL_PLAY_FINAL_SPEAR, point, 6);
        Require(rsSetSkillRangeAttack(pikeman.get(), nullptr, &spear.attack, &spear.area, &spear.packet) &&
            spear.area.AttackSize == Final_Spear_Range[point - 1] && spear.area.AttackState == 0 &&
            spear.area.Power >= Final_Spear_Damage[point - 1][0] && spear.area.Power <= Final_Spear_Damage[point - 1][1],
            "Final Spear damage mismatch");
        RangeHit seven(SKILL_PLAY_FINAL_SPEAR, point, 7);
        Require(!rsSetSkillRangeAttack(pikeman.get(), nullptr, &seven.attack, &seven.area, &seven.packet),
            "Final Spear hit more than six");

        // Nature Splash and Circle Trap: the attack roll raised by their rate.
        auto archer = Player(JOBCODE_ARCHER, 90);
        RangeHit splash(SKILL_PLAY_NATURE_SPLASH, point, 3);
        Require(rsSetSkillRangeAttack(archer.get(), nullptr, &splash.attack, &splash.area, &splash.packet) &&
            splash.area.AttackSize == Nature_Splash_Range[point - 1] &&
            splash.area.Power == 100 + 100 * Nature_Splash_Damage[point - 1] / 100, "Nature Splash damage mismatch");
        RangeHit trap(SKILL_PLAY_CIRCLE_TRAP, point, 3);
        Require(rsSetSkillRangeAttack(archer.get(), nullptr, &trap.attack, &trap.area, &trap.packet) &&
            trap.area.AttackSize == Circle_Trap_Range[point - 1] &&
            trap.area.Power == 100 + 100 * Circle_Trap_Damage[point - 1] / 100, "Circle Trap damage mismatch");

        // Crescent Moon and Galaxy Coup: the attack roll raised by their rate around the target.
        auto knight = Player(JOBCODE_KNIGHT, 90);
        RangeHit moon(SKILL_PLAY_CRESCENT_MOON, point, 3);
        Require(rsSetSkillRangeAttack(knight.get(), nullptr, &moon.attack, &moon.area, &moon.packet) &&
            moon.area.AttackSize == Crescent_Moon_Range[point - 1] &&
            moon.area.Power == 100 + 100 * Crescent_Moon_Damage[point - 1] / 100, "Crescent Moon damage mismatch");
        auto atalanta = Player(JOBCODE_ATALANTA, 90);
        RangeHit coup(SKILL_PLAY_GALAXY_COUP, point, 3);
        Require(rsSetSkillRangeAttack(atalanta.get(), nullptr, &coup.attack, &coup.area, &coup.packet) &&
            coup.area.AttackSize == Galaxy_Coup_Range[point - 1] &&
            coup.area.Power == 100 + 100 * Galaxy_Coup_Damage[point - 1] / 100, "Galaxy Coup damage mismatch");
        RangeHit foreign(SKILL_PLAY_GALAXY_COUP, point, 3);
        Require(!rsSetSkillRangeAttack(knight.get(), nullptr, &foreign.attack, &foreign.area, &foreign.packet),
            "Another class used Galaxy Coup");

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
        const int raised = 1000 + 1000 * Amplified_Damage[point - 1] / 100;
        Require(reaper.attack.Power == raised + raised * Dancing_Reaper_Damage[point - 1] / 100, "Amplified on a skill hit");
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
        Require(rsAbsorbByBuff(pikeman->dwSkill_Amplified_Time, pikeman->dwSkill_Amplified_Param, Amplified_Absorb, taken) &&
            taken == 100 - Amplified_Absorb[point - 1], "Amplified damage taken");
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
    Require(knight->dwSkill_HolyBenedic_Time == dwPlayServTime + Holy_Benedic_Time[9] * 1000 &&
        knight->dwSkill_HolyBenedic_Param == static_cast<DWORD>(Holy_Benedic_Undead[9]), "Holy Benedic on the caster");
    cast(knight, SKILL_PLAY_HOLY_BENEDIC, 4, friendly->dwObjectSerial);
    Require(friendly->dwSkill_HolyBenedic_Param == static_cast<DWORD>(Holy_Benedic_Undead[3]), "Holy Benedic on another player");
    cast(knight, SKILL_PLAY_HOLY_BENEDIC, 10, friendly->dwObjectSerial);
    Require(friendly->dwSkill_HolyBenedic_Param == static_cast<DWORD>(Holy_Benedic_Undead[3]), "A running Holy Benedic was refreshed");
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
    Require(rsProcessSkillPartyUser(atalanta, &party) && atalanta->dwSkill_HolyBenedic_Param == static_cast<DWORD>(Holy_Benedic_Undead[5]),
        "Holy Benedic on a party member");
    Require(!rsProcessSkillPartyUser(friendly, &party) && friendly->dwSkill_HolyBenedic_Param == static_cast<DWORD>(Holy_Benedic_Undead[3]),
        "A party member's running Holy Benedic was refreshed");

    cast(atalanta, SKILL_PLAY_TALARIA, 7, 0);
    Require(atalanta->dwSkill_Talaria_Time == dwPlayServTime + Talaria_Time[6] * 1000 && atalanta->dwSkill_Talaria_Param == 7,
        "Talaria on the caster");
    cast(atalanta, SKILL_PLAY_TALARIA, 2, knight->dwObjectSerial);
    Require(knight->dwSkill_Talaria_Param == 2, "Talaria on another player");
    cast(knight, SKILL_PLAY_TALARIA, 10, 0);
    Require(knight->dwSkill_Talaria_Param == 2, "Another class used Talaria");
    rsUpdateTalaria();
    Require(atalanta->dwSkill_Talaria_Time && knight->dwSkill_Talaria_Time, "Talaria ended early");
    dwPlayServTime += Talaria_Time[6] * 1000;
    rsUpdateTalaria();
    Require(!atalanta->dwSkill_Talaria_Time && !atalanta->dwSkill_Talaria_Param && !knight->dwSkill_Talaria_Time,
        "Talaria did not end");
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
    TestStunsAndDrain();
    TestPowerEnhancement();
    TestAmplified();
    TestBloodyBerserker();
    TestPlayerBuffs();
    std::cout << "Original classes' tier 5: tiers, strikes, stun, areas and buffs checked on the server.\n";
    return 0;
}
