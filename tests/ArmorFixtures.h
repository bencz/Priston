#pragma once

#include "game/items/ItemTypes.h"

namespace ArmorFixtures
{
struct Expected
{
    DWORD code;
    const char* category;
    const char* name;
    int asset, level, strength, talent, defense;
    float absorb;
    int specialDefense;
    float specialAbsorb;
};

inline constexpr Expected Added[] = {
    {sinDA1 | sin26, "DA126", "Magic Armor",     25,103,224,90,470,29.1f,54,1.5f},
    {sinDA1 | sin27, "DA127", "Cronus Armor",    26,108,232,90,500,31.8f,56,1.5f},
    {sinDA1 | sin28, "DA128", "Mythology Armor", 27,118,240,90,530,34.5f,58,1.6f},
    {sinDA1 | sin29, "DA129", "Deadly Armor",    28,123,248,95,660,37.2f,60,1.7f},
    {sinDA1 | sin30, "DA301", "Flame Armor",     29,130,256,95,1050,39.9f,62,1.8f},
    {sinDA1 | sin56, "DA302", "Verus Armor",     30,140,264,95,1440,42.6f,64,1.9f},
    {sinDA1 | sin57, "DA303", "Abyssal Armor",   31,165,364,100,1830,45.3f,66,2.0f},
    {sinDA1 | sin58, "DA304", "Verthex Armor",   32,172,414,105,2230,55.3f,68,2.1f},
};

inline bool IsAdded(DWORD code)
{
    for (const auto& armor : Added) if (armor.code == code) return true;
    return false;
}
}
