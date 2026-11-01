#include "SkillServerFixtures.h"

#include <iostream>

using namespace SkillServerFixtures;

namespace
{
// The damage bounds the ePT formula gives, from the SPELL_DAMAGE row.
void SpellBounds(const SPELL_DAMAGE& spell, int level, int spirit, int weaponMin, int weaponMax, int bound[2])
{
    const int weapon[2] = {weaponMin, weaponMax};
    for (int i = 0; i < 2; ++i)
    {
        bound[i] = spell.Base[i] + level * spell.LevelPercent / 100 + spell.WeaponMultiplier[i] * weapon[i];
        if (spell.SpiritDivisor[i]) bound[i] += spirit / spell.SpiritDivisor[i];
    }
}

void TestTierLevels()
{
    struct Tier { int play; int level; };
    const Tier tiers[] = {
        {SKILL_PLAY_DARK_BOLT, 9}, {SKILL_PLAY_DARK_WAVE, 9}, {SKILL_PLAY_CURSE_LAZY, 9},
        {SKILL_PLAY_SPIRITUAL_FLARE, 19}, {SKILL_PLAY_SOUL_MANACLE, 19}, {SKILL_PLAY_CHASING_HUNT, 19},
        {SKILL_PLAY_ADVENT_MIGAL, 19},
        {SKILL_PLAY_RAIN_MAKER, 39}, {SKILL_PLAY_LAND_OF_GHOST, 39}, {SKILL_PLAY_HAUNT, 39}, {SKILL_PLAY_SCRATCH, 39},
        {SKILL_PLAY_RECALL_BLOODYKNIGHT, 59}, {SKILL_PLAY_JUDGEMENT, 59}, {SKILL_PLAY_ADVENT_MIDRANDA, 59},
        {SKILL_PLAY_MOURNING_OF_PRAY, 59},
    };
    for (const auto& tier : tiers) RequireTier(JOBCODE_SHAMAN, tier.play, tier.level);
}

void TestSingleTargetSpells()
{
    auto shaman = Player(JOBCODE_SHAMAN, 80);
    auto magician = Player(JOBCODE_MAGICIAN, 80);
    auto monster = Monster(200);
    struct Spell { int play; const SPELL_DAMAGE* table; bool element; };
    const Spell spells[] = {
        {SKILL_PLAY_DARK_BOLT, SkillLevelSpells<SKILL_DARK_BOLT, SkillColumn::Damage>().data(), true},
        {SKILL_PLAY_SCRATCH, SkillLevelSpells<SKILL_SCRATCH, SkillColumn::Damage>().data(), false},
        {SKILL_PLAY_JUDGEMENT, SkillLevelSpells<SKILL_JUDGEMENT, SkillColumn::Damage>().data(), false},
    };
    for (const auto& spell : spells)
        for (int point = 1; point <= 10; ++point)
        {
            SingleHit hit(spell.play, point, 0, 90, 30, 50);
            Require(rsSetSkillAttack(shaman.get(), monster.get(), &hit.attack, &hit.packet), "Shaman spell refused");
            int bound[2];
            SpellBounds(spell.table[point - 1], 80, 90, 30, 50, bound);
            Require(hit.attack.Power >= bound[0] && hit.attack.Power <= bound[1], "Spell damage outside its formula");
            Require(hit.packet.Critical[0] == 0, "A spell can be critical");
            Require(((hit.attack.AttackState >> 16) & 0xF) == (spell.element ? 0 : 0xF), "Spell element mismatch");
            SingleHit other(spell.play, point, 0);
            Require(!rsSetSkillAttack(magician.get(), monster.get(), &other.attack, &other.packet),
                "Another class used a Shaman spell");
        }

    // The weapon part can not exceed the character's damage limit.
    SingleHit capped(SKILL_PLAY_JUDGEMENT, 10, 0, 0, 30000, 30000);
    rsSetSkillAttack(shaman.get(), monster.get(), &capped.attack, &capped.packet);
    int bound[2];
    SpellBounds(SkillLevelSpells<SKILL_JUDGEMENT, SkillColumn::Damage>()[9], 80, 0, shaman->sLimitDamage[0], shaman->sLimitDamage[1], bound);
    Require(capped.attack.Power <= bound[1], "Spell weapon damage was not capped");

    // Scratch divides Spirit by 3 and 2 as the original binaries do.
    Require(SkillLevelSpells<SKILL_SCRATCH, SkillColumn::Damage>()[0].SpiritDivisor[0] == 3 && SkillLevelSpells<SKILL_SCRATCH, SkillColumn::Damage>()[0].SpiritDivisor[1] == 2, "Scratch Spirit divisors changed");
}

void TestHoldAndDrain()
{
    auto shaman = Player(JOBCODE_SHAMAN, 80);
    for (int point = 1; point <= 10; ++point)
    {
        auto monster = Monster(201, 0);
        SingleHit manacle(SKILL_PLAY_SOUL_MANACLE, point, 500);
        Require(rsSetSkillAttack(shaman.get(), monster.get(), &manacle.attack, &manacle.packet), "Soul Manacle refused");
        Require(monster->PlayStopCount == 0, "Soul Manacle held before the hit was validated");
        rsSkillHitEffect(shaman.get(), monster.get(), manacle.packet.SkillCode, monster->smCharInfo.Life[0]);
        Require(manacle.attack.Power == 0 && monster->PlayStopCount == (SkillLevels<SKILL_SOUL_MANACLE, SkillColumn::Time>()[point - 1] << 4),
            "Soul Manacle did not hold the monster");

        auto boss = Monster(202, 0);
        boss->smCharInfo.wPlayClass[0] = 1;
        SingleHit bossHit(SKILL_PLAY_SOUL_MANACLE, point, 0);
        rsSetSkillAttack(shaman.get(), boss.get(), &bossHit.attack, &bossHit.packet);
        rsSkillHitEffect(shaman.get(), boss.get(), bossHit.packet.SkillCode, boss->smCharInfo.Life[0]);
        Require(boss->PlayStopCount == 0, "A boss was held");

        auto victim = Monster(203, 20000);
        victim->smCharInfo.Resistance[sITEMINFO_BIONIC] = 20;
        SingleHit haunt(SKILL_PLAY_HAUNT, point, 0);
        Require(rsSetSkillAttack(shaman.get(), victim.get(), &haunt.attack, &haunt.packet), "Haunt refused");
        Require(haunt.attack.Power >= SkillLevelRanges<SKILL_HAUNT, SkillColumn::Damage>()[point - 1][0] && haunt.attack.Power <= SkillLevelRanges<SKILL_HAUNT, SkillColumn::Damage>()[point - 1][1],
            "Haunt damage outside its table");
        Require(victim->smCharInfo.Life[0] == 20000, "Haunt drained before the hit was validated");
        rsSkillHitEffect(shaman.get(), victim.get(), haunt.packet.SkillCode, victim->smCharInfo.Life[0]);
        const int absorb = SkillLevels<SKILL_HAUNT, SkillColumn::LifeAbsorb>()[point - 1] - SkillLevels<SKILL_HAUNT, SkillColumn::LifeAbsorb>()[point - 1] * 20 / 100;
        Require(victim->smCharInfo.Life[0] == 20000 - 20000 * absorb / 100, "Haunt drained the wrong life");
    }
}

void TestAreas()
{
    auto shaman = Player(JOBCODE_SHAMAN, 80);
    auto target = Monster(100);
    for (int point = 1; point <= 10; ++point)
    {
        RangeHit wave(SKILL_PLAY_DARK_WAVE, point, 3, 60);
        Require(rsSetSkillRangeAttack(shaman.get(), target.get(), &wave.attack, &wave.area, &wave.packet) &&
            wave.area.AttackSize == SkillLevels<SKILL_DARK_WAVE, SkillColumn::Area>()[point - 1] && wave.area.AttackState == 0, "Dark Wave refused");
        int bound[2];
        SpellBounds(SkillLevelSpells<SKILL_DARK_WAVE, SkillColumn::Damage>()[point - 1], 80, 60, 100, 100, bound);
        Require(wave.area.Power >= bound[0] * 70 / 100 && wave.area.Power <= bound[1] * 70 / 100 &&
            wave.attack.Power >= bound[0] * 30 / 100 && wave.attack.Power <= bound[1] * 30 / 100,
            "Dark Wave is not 70% to the area and 30% more to its target");

        for (const int play : {SKILL_PLAY_SPIRITUAL_FLARE, SKILL_PLAY_LAND_OF_GHOST, SKILL_PLAY_MOURNING_OF_PRAY})
        {
            RangeHit area(play, point, 3, 60);
            Require(rsSetSkillRangeAttack(shaman.get(), nullptr, &area.attack, &area.area, &area.packet) &&
                area.area.AttackState == 0, "Shaman area refused");
        }

        RangeHit curse(SKILL_PLAY_CURSE_LAZY, point, 3);
        Require(rsSetSkillRangeAttack(shaman.get(), nullptr, &curse.attack, &curse.area, &curse.packet) &&
            curse.area.AttackState == 9 && curse.area.Power == 0 && curse.area.AttackSize == SkillLevels<SKILL_CURSE_LAZY, SkillColumn::Area>()[point - 1],
            "Curse Lazy is not a slowing area");

        // The monster it reaches wakes from a stun, slows, and carries the curse for the clients as long.
        auto cursed = Monster(100);
        cursed->PlayStunCount = 50;
        rsApplyCurseLazy(cursed.get(), point - 1);
        Require(cursed->PlayStunCount == 0 && cursed->PlaySlowCount == SkillLevels<SKILL_CURSE_LAZY, SkillColumn::Time>()[point - 1] * 17 &&
            cursed->PlaySlowSpeed == 240 - 240 * SkillLevels<SKILL_CURSE_LAZY, SkillColumn::Speed>()[point - 1] / 100 &&
            cursed->PlayCurseLazy == cursed->PlaySlowCount, "Curse Lazy did not curse the monster");

        RangeHit chase(SKILL_PLAY_CHASING_HUNT, point, 3);
        Require(rsSetSkillRangeAttack(shaman.get(), nullptr, &chase.attack, &chase.area, &chase.packet) &&
            chase.area.AttackState == 10 && chase.area.AttackSize == SkillLevels<SKILL_COMPULSION, SkillColumn::Area>()[point - 1],
            "Chasing Hunt is not a taunt");
    }

    // Party members of any level echo Mourning of Pray, only while Migal or Midranda is with them.
    auto knight = Player(JOBCODE_KNIGHT, 30);
    RangeHit echo(SKILL_PLAY_MOURNING_OF_PRAY, 10, 3, 60);
    Require(!rsSetSkillRangeAttack(knight.get(), nullptr, &echo.attack, &echo.area, &echo.packet),
        "Mourning of Pray echoed without a companion");
    knight->dwSkill_AdventMigal_Time = dwPlayServTime + 60000;
    RangeHit echoed(SKILL_PLAY_MOURNING_OF_PRAY, 10, 3, 60);
    Require(rsSetSkillRangeAttack(knight.get(), nullptr, &echoed.attack, &echoed.area, &echoed.packet),
        "Mourning of Pray echo refused with Migal");
    knight->smCharInfo.Level = 80;
    RangeHit wave(SKILL_PLAY_DARK_WAVE, 10, 3, 60);
    Require(!rsSetSkillRangeAttack(knight.get(), nullptr, &wave.attack, &wave.area, &wave.packet),
        "Another class used a Shaman area");
}

void TestTierFive()
{
    for (const int play : {SKILL_PLAY_CREED, SKILL_PLAY_PRESS_OF_DEITY, SKILL_PLAY_GHOSTLY_NAIL})
        RequireTier(JOBCODE_SHAMAN, play, 79);

    auto shaman = Player(JOBCODE_SHAMAN, 90);
    auto magician = Player(JOBCODE_MAGICIAN, 90);
    auto monster = Monster(600);
    for (int point = 1; point <= 10; ++point)
    {
        // Ghostly Nail: weapon x(point+3), the level and Spirit/2..Spirit; no element, never critical.
        SingleHit nail(SKILL_PLAY_GHOSTLY_NAIL, point, 0, 90, 30, 50);
        nail.packet.Critical[0] = 30;
        Require(rsSetSkillAttack(shaman.get(), monster.get(), &nail.attack, &nail.packet), "Ghostly Nail refused");
        int bound[2];
        SpellBounds(SkillLevelSpells<SKILL_GHOSTLY_NAIL, SkillColumn::Damage>()[point - 1], 90, 90, 30, 50, bound);
        Require(bound[0] == SkillLevelSpells<SKILL_GHOSTLY_NAIL, SkillColumn::Damage>()[point - 1].Base[0] + 90 + 30 * (point + 3) + 45 &&
            bound[1] == SkillLevelSpells<SKILL_GHOSTLY_NAIL, SkillColumn::Damage>()[point - 1].Base[1] + 90 + 50 * (point + 3) + 90, "Ghostly Nail formula changed");
        Require(nail.attack.Power >= bound[0] && nail.attack.Power <= bound[1] && nail.packet.Critical[0] == 0 &&
            ((nail.attack.AttackState >> 16) & 0xF) == 0xF, "Ghostly Nail damage mismatch");
        SingleHit other(SKILL_PLAY_GHOSTLY_NAIL, point, 0);
        Require(!rsSetSkillAttack(magician.get(), monster.get(), &other.attack, &other.packet), "Another class used Ghostly Nail");

        // Press Of Deity: weapon x2..x6 by point; its own range is the server's tolerance.
        RangeHit deity(SKILL_PLAY_PRESS_OF_DEITY, point, 3, 60);
        Require(rsSetSkillRangeAttack(shaman.get(), monster.get(), &deity.attack, &deity.area, &deity.packet) &&
            deity.area.AttackState == 0 && deity.area.AttackSize == SkillLevels<SKILL_PRESS_OF_DEITY, SkillColumn::Range>()[point - 1], "Press Of Deity refused");
        SpellBounds(SkillLevelSpells<SKILL_PRESS_OF_DEITY, SkillColumn::Damage>()[point - 1], 90, 60, 100, 100, bound);
        Require(SkillLevelSpells<SKILL_PRESS_OF_DEITY, SkillColumn::Damage>()[point - 1].WeaponMultiplier[0] == 2 + (point - 1) / 2,
            "Press Of Deity weapon multiplier changed");
        Require(deity.area.Power >= bound[0] && deity.area.Power <= bound[1], "Press Of Deity damage mismatch");
    }
}
}

int RunShamanSkillServerTests()
{
    TestTierLevels();
    TestSingleTargetSpells();
    TestHoldAndDrain();
    TestAreas();
    TestTierFive();
    std::cout << "Shaman skills: tiers, spell formulas, hold, drain, areas and tier 5 checked on the server.\n";
    return 0;
}
