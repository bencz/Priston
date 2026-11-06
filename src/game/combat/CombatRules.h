#pragma once

#include "game/items/ItemConstants.h"

// Damage rules shared by the client, the server and the balance model (tools/BalanceModel.cpp).
namespace Priston::Combat
{
constexpr int CRITICAL_PERCENT = 170;

// A critical hit deals 170% of the rolled power, plus the attacker's Assassin's Eye bonus percent.
inline int CriticalPower(int power, int addedPercent = 0)
{
    return power * (CRITICAL_PERCENT + addedPercent) / 100;
}

// A staff or a phantom in hand never deals a critical hit: the client sends no critical chance for it.
inline bool WeaponCanCritical(unsigned int weaponCode)
{
    const unsigned int family = weaponCode & sinITEM_MASK2;
    return family != sinWM1 && family != sinWN1;
}

// A monster's absorption takes its percent of a hit.
inline int AbsorbPercent(int power, int absorption)
{
    return power - power * absorption / 100;
}

// A player with a shield blocks at most this percent of the hits.
constexpr int SHIELD_BLOCK_MOST = 50;

// A player's absorption is taken from a hit on the player, which still costs at least one point of life.
inline int AbsorbFlat(int power, int absorption)
{
    const int damage = power - absorption;
    return damage <= 0 ? 1 : damage;
}

// A hit of more than a quarter of the life of a monster above the attacker's level is rolled again between an
// eighth and a quarter of it.
inline int CutHitLeast(int life)
{
    return life / 8;
}
inline int CutHitMost(int life)
{
    return life / 4;
}
inline bool HitIsCut(int damage, int life, int targetLevel, int attackerLevel)
{
    return CutHitMost(life) < damage && targetLevel > attackerLevel;
}
}
