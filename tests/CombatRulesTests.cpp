#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "game/combat/CombatRules.h"

#include <stdexcept>
#include <string>

namespace
{
void Require(bool ok, const std::string &message)
{
    if (!ok)
        throw std::runtime_error(message);
}

void TestDamageRules()
{
    using namespace Priston::Combat;
    Require(CriticalPower(100) == 170 && CriticalPower(7) == 11, "a critical hit is not 170% of the power");
    Require(AbsorbPercent(200, 25) == 150 && AbsorbPercent(99, 50) == 50 && AbsorbPercent(80, 0) == 80,
        "a monster's absorption is not a percent of the hit");
    Require(AbsorbFlat(100, 30) == 70 && AbsorbFlat(30, 30) == 1 && AbsorbFlat(10, 40) == 1,
        "a player's absorption is not taken from the hit, or a landed hit costs nothing");
    Require(CutHitLeast(1000) == 125 && CutHitMost(1000) == 250, "the cut hit's range is not an eighth to a quarter");
    Require(HitIsCut(251, 1000, 31, 30) && !HitIsCut(250, 1000, 31, 30) && !HitIsCut(900, 1000, 30, 30),
        "a hit on a stronger monster is cut at the wrong size or level");
    Require(SHIELD_BLOCK_MOST == 50, "the shield's block limit changed");
}

// Accuracy_Table (game/skills/sinTable.h): ..., {-20,68}, {0,69}, {10,70}, ..., {60,75}, {70,76}, ..., {2500,95}.
void TestAccuracyLookups()
{
    smCHAR_INFO player{};
    player.Level = 50;
    player.Defence = 1000;
    player.Attack_Rating = 1000;
    smCHAR_INFO *previous = sinChar;
    sinChar = &player;
    // The monster's difference is (accuracy - defence) * 2; a row's upper bound belongs to it, and a monster off the
    // table takes its first or last chance, whatever lookup ran before.
    Require(sinGetMonsterAccuracy(50, 1000) == 69 && sinGetMonsterAccuracy(50, 1005) == 70 &&
        sinGetMonsterAccuracy(50, 990) == 68 && sinGetMonsterAccuracy(50, 1003) == 70,
        "a monster's accuracy around the player's defence takes the wrong row");
    sinGetAccuracy(50, 0);
    Require(sinGetMonsterAccuracy(50, 9000) == 95, "a monster far above the table keeps the last lookup's chance");
    sinGetAccuracy(50, 5000);
    Require(sinGetMonsterAccuracy(50, 0) == 50, "a monster far below the table keeps the last lookup's chance");
    Require(sinGetMonsterAccuracy(60, 1000) == 74, "a stronger monster's level does not raise its chance");
    // The player's own lookup: the difference times 1.4, 69 at equal rating and defence.
    Require(sinGetAccuracy(50, 1000) == 69 && sinGetAccuracy(50, 950) == 76, "the player's hit chance changed");
    // Between actors the same scaling; equal rating and defence (a difference of 0, the {0,69} row's bound) take that row.
    Require(sinGetPVPAccuracy(50, 1050, 50, 1000) == 76 && sinGetPVPAccuracy(50, 1000, 50, 1000) == 69,
        "an actor's hit chance on a row's bound keeps the last lookup's chance");
    sinChar = previous;
}
} // namespace

int RunCombatRulesTests()
{
    TestDamageRules();
    TestAccuracyLookups();
    return 0;
}
