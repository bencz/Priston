#pragma once

#include "game/quests/ChangeJob5Quest.h"
#include "ArmorFixtures.h"
#include "RobeFixtures.h"
#include "WikiEquipmentFixtures.h"
#include "WikiAccessoriesFixtures.h"
#include "WikiMeleeWeaponsFixtures.h"
#include "WikiRangedWeaponsFixtures.h"
#include "WikiMagicWeaponsFixtures.h"
#include <iterator>

namespace WikiItemFixtures
{
// Daggers, phantoms and vambraces: tiers 01-37 and 51-53, 57 each, plus vambraces 54-56.
inline constexpr std::size_t ClassWeaponCount = 3 * 41 + 3;
// Quest items added for the tier-5 job change quest.
inline constexpr DWORD QuestTokens[] = {Priston::ChangeJob5Quest::MOON_STONE, Priston::ChangeJob5Quest::GEM_OF_HESTIAN};

inline constexpr std::size_t AddedCount = ClassWeaponCount + std::size(QuestTokens) + std::size(ArmorFixtures::Added) +
    std::size(RobeFixtures::Added) + std::size(WikiEquipmentFixtures::AddedCodes) +
    std::size(WikiAccessoriesFixtures::Added) + std::size(WikiMeleeWeaponsFixtures::Added) +
    std::size(WikiRangedWeaponsFixtures::Added) + std::size(WikiMagicWeaponsFixtures::Added);

inline bool IsAdded(DWORD code)
{
    if (ArmorFixtures::IsAdded(code) || RobeFixtures::IsAdded(code)) return true;
    for (DWORD added : QuestTokens) if (added == code) return true;
    const DWORD family = code & sinITEM_MASK2;
    if (family == sinWD1 || family == sinWN1 || family == sinWV1) return true;
    for (DWORD added : WikiEquipmentFixtures::AddedCodes) if (added == code) return true;
    for (const auto& added : WikiAccessoriesFixtures::Added) if (added.code == code) return true;
    for (const auto& added : WikiMeleeWeaponsFixtures::Added) if (added.code == code) return true;
    for (const auto& added : WikiRangedWeaponsFixtures::Added) if (added.code == code) return true;
    for (const auto& added : WikiMagicWeaponsFixtures::Added) if (added.code == code) return true;
    return false;
}
}
