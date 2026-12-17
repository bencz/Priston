#pragma once

#include "game/items/ItemConstants.h"
#include "game/skills/SkillSlots.h"

#include <cstddef>

// What the game charges for a service. The client shows these and the server charges them; a payment names the
// service and the server computes the amount.
namespace Priston::Fees
{
// Learning a skill's next point at a skill master: the slot's base plus its step per point already learned.
constexpr int SkillLearnBase[SKILL_SLOT_COUNT] = {500, 1000, 1500, 2000, 3000, 5000, 7000, 9000, 10000, 12000, 15000,
    20000, 25000, 30000, 35000, 40000, 50000, 60000, 70000, 80000};
constexpr int SkillLearnStep[SKILL_SLOT_COUNT] = {500, 600, 700, 800, 1000, 1200, 1400, 1600, 2000, 2500, 3000, 4000,
    5000, 6000, 7000, 8000, 10000, 12000, 14000, 16000};
// The warp gates past the first four, by gate (GateUseIndex - 4).
constexpr int WarpGate[10] = {100, 300, 500, 1000, 2000, 4000, 0, 0, 0, 0};
// The teleport destinations, by destination.
constexpr int Teleport[4] = {100, 100, 500, 1000};

// Making a force orb, per sheltom 01-14, and alike for the magic sheltoms 21-34.
constexpr int ForceOrb[14] = {200, 500, 1000, 2000, 4000, 5000, 10000, 20000, 30000, 40000, 50000, 60000, 70000, 80000};

// The services smTRANSCODE_PAYMENT_MONEY names (WParam); LParam is the slot, gate or destination.
// Repair: LParam is the item code, SParam its price, EParam its durability (low word) and maximum (high word).
enum class Payment { SkillLearning = 1, WarpGate = 2, Teleport = 3, Repair = 4 };

// -1 for a slot or a point outside the tables.
constexpr int SkillLearning(int slot, int point)
{
    return slot >= 0 && slot < SKILL_SLOT_COUNT && point >= 0 ? SkillLearnBase[slot] + SkillLearnStep[slot] * point : -1;
}

template <std::size_t N>
constexpr int At(const int (&table)[N], int index)
{
    return index >= 0 && index < static_cast<int>(N) ? table[index] : -1;
}

// The force orb fee of one sheltom by its item code; 0 for anything else.
constexpr int ForceOrbFee(unsigned long itemCode)
{
    // The number is the code's low word, as the force orb craft converts it (sin01 = 0x0100).
    const unsigned long low = itemCode & 0xFFFF;
    if (low & 0xFF) return 0;
    const int number = static_cast<int>(low >> 8);
    if (number >= 1 && number <= 14) return ForceOrb[number - 1];
    if (number >= 21 && number <= 34) return ForceOrb[number - 21];
    return 0;
}

// Smelting, by what the first slot holds: ore into a crystal, a crystal into a gem.
constexpr int SmeltingOre = 25000;
constexpr int SmeltingCrystal = 50000;
constexpr int Smelting(unsigned long firstItemCode)
{
    return (firstItemCode & sinITEM_MASK2) == sinPR1 ? SmeltingOre :
        (firstItemCode & sinITEM_MASK2) == sinPR2 ? SmeltingCrystal : 0;
}

// Manufacturing an item from runes costs a third of the item's price.
constexpr int Manufacture(int madeItemPrice)
{
    return madeItemPrice / 3;
}

// Repairing an item to full durability: an eighth of what its wear takes off its price, with the client's float
// arithmetic (a durability of 0 counts as 1). No castle tax applies.
inline int Repair(int price, int durability, int maxDurability)
{
    const float now = static_cast<float>(durability ? durability : 1);
    const float most = static_cast<float>(maxDurability ? maxDurability : 1);
    const float value = static_cast<float>(price);
    const int pureSellPrice = static_cast<int>((value * (now / most)) + (value - (value * (now / most))) * 0.25);
    return (price - pureSellPrice) / 8;
}

// The price an item of this definition can carry: its own, or 20% more when made for a class (CreateDefItem).
constexpr bool ItemPrice(int price, int definitionPrice)
{
    return price == definitionPrice || price == definitionPrice + (definitionPrice * 2) / 10;
}

// A fee with the Bless Castle tax the castle lord sets, in percent.
constexpr int WithTax(int fee, int taxPercent)
{
    return fee + fee * taxPercent / 100;
}
}
