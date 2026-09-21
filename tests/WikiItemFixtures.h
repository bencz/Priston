#pragma once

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
inline constexpr std::size_t AddedCount = std::size(ArmorFixtures::Added) +
    std::size(RobeFixtures::Added) + std::size(WikiEquipmentFixtures::AddedCodes) +
    std::size(WikiAccessoriesFixtures::Added) + std::size(WikiMeleeWeaponsFixtures::Added) +
    std::size(WikiRangedWeaponsFixtures::Added) + std::size(WikiMagicWeaponsFixtures::Added);

inline bool IsAdded(DWORD code)
{
    if (ArmorFixtures::IsAdded(code) || RobeFixtures::IsAdded(code)) return true;
    for (DWORD added : WikiEquipmentFixtures::AddedCodes) if (added == code) return true;
    for (const auto& added : WikiAccessoriesFixtures::Added) if (added.code == code) return true;
    for (const auto& added : WikiMeleeWeaponsFixtures::Added) if (added.code == code) return true;
    for (const auto& added : WikiRangedWeaponsFixtures::Added) if (added.code == code) return true;
    for (const auto& added : WikiMagicWeaponsFixtures::Added) if (added.code == code) return true;
    return false;
}
}
