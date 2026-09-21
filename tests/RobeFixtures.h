#pragma once

#include "game/items/ItemTypes.h"

namespace RobeFixtures
{
struct Expected
{
    DWORD code;
    const char* category;
    const char* name;
    int level, spirit, talent, defenseMin, defenseMax;
    float absorbMin, absorbMax;
    int specialDefenseMin, specialDefenseMax;
    float specialAbsorbMin, specialAbsorbMax, manaMin, manaMax;
    int resistanceMin, resistanceMax, fireMin, fireMax;
    int weight, price;
};

// Official standard-server table; the second DA226 table applies to Cronus.
// https://wiki.priston.com.br/index.php/ROUP%C3%95ES
inline constexpr Expected Added[] = {
    {sinDA2 | sin26, "DA226", "Magic Robe",     103,221,90,370,390,24.2f,24.6f,40,45,1.1f,1.6f,3.4f,3.7f,11,17,11,17,104,1300000},
    {sinDA2 | sin27, "DA227", "Freyja Robe",    108,228,90,390,410,26.4f,26.8f,45,50,1.1f,1.7f,3.7f,4.0f,11,17,11,17,110,1400000},
    {sinDA2 | sin28, "DA228", "Mythology Robe", 118,235,90,420,440,28.6f,29.0f,50,55,1.2f,1.8f,4.0f,4.3f,11,17,11,17,116,1800000},
    {sinDA2 | sin29, "DA229", "Deadly Robe",    123,242,90,550,570,30.8f,31.2f,55,60,1.3f,1.9f,4.3f,4.6f,11,17,11,17,122,2100000},
    {sinDA2 | sin30, "DA401", "Flame Robe",     130,249,90,940,960,33.0f,33.5f,57,62,1.4f,2.0f,4.5f,4.8f,11,17,11,17,128,2300000},
    {sinDA2 | sin56, "DA402", "Verus Robe",     140,256,90,1330,1350,35.2f,35.7f,59,64,1.5f,2.1f,4.7f,5.0f,11,17,11,17,128,2300000},
    {sinDA2 | sin57, "DA403", "Abyssal Robe",   165,356,95,1720,1740,37.4f,37.9f,61,66,1.6f,2.2f,4.9f,5.2f,11,17,11,17,128,2300000},
    {sinDA2 | sin58, "DA404", "Verthex Robe",   172,406,100,2120,2140,47.4f,47.9f,63,68,1.7f,2.3f,5.1f,5.4f,10,16,13,19,128,2300000},
};

inline bool IsAdded(DWORD code)
{
    for (const auto& robe : Added) if (robe.code == code) return true;
    return false;
}
}
