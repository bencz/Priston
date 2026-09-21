#pragma once
#include "game/items/ItemTypes.h"

namespace WikiMagicWeaponsFixtures
{
struct Expected
{
    DWORD code;
    const char* category;
    const char* name;
    int damage[4], critical, range, attack[2], block;
    int level, strength, spirit, talent;
    float magic[2], mana[2];
    int specialCritical, weight, price, durability[2];
};
// Standard-server cards, including their explicit two-hand marker:
// https://wiki.priston.com.br/index.php/Cajados/Varinhas
// https://wiki.priston.com.br/index.php/Foices
inline constexpr Expected Added[] = {
    {sinWM1|sin27,"WM127","Black Staff",{85,88,103,105},12,220,{203,213},11,115,75,220,95,{12,18},{2.8f,3.1f},0,52,1450000,{180,190}},
    {sinWM1|sin28,"WM128","Mythology Staff",{102,105,121,123},12,220,{213,223},11,118,75,219,95,{12,18},{2.8f,3.1f},0,68,2900000,{130,150}},
    {sinWM1|sin29,"WM129","Deadly Staff",{112,115,131,134},12,225,{223,233},12,123,75,226,100,{12,18},{3.0f,3.3f},0,74,3200000,{130,150}},
    {sinWM1|sin30,"WM130","Flame Staff",{124,127,143,146},12,233,{233,243},12,130,75,233,100,{13,20},{3.2f,3.5f},0,80,3400000,{130,150}},
    {sinWM1|sin31,"WM131","Verus Staff",{136,139,155,158},12,241,{243,253},12,140,75,240,100,{13,20},{3.4f,3.7f},0,80,3400000,{130,150}},
    {sinWM1|sin32,"WM132","Abyssal Staff",{160,163,179,182},13,249,{253,263},13,165,80,247,110,{14,22},{3.6f,3.9f},0,80,1980000,{220,230}},
    {sinWM1|sin33,"WM133","Verthex Staff",{193,196,213,216},14,257,{263,273},13,172,80,254,115,{15,24},{3.8f,4.1f},0,80,1980000,{220,230}},
    {sinWP1|sin26,"WP126","Black Scythe",{76,79,123,126},20,0,{217,240},18,115,205,0,100,{0,0},{0,0},4,90,2050000,{186,208}},
    {sinWP1|sin27,"WP127","Mythology Spear",{81,84,129,132},20,0,{229,252},18,118,205,0,95,{0,0},{0,0},4,91,3000000,{135,155}},
    {sinWP1|sin28,"WP128","Deadly Spear",{94,97,142,145},20,0,{241,264},18,123,212,0,100,{0,0},{0,0},4,97,3300000,{135,155}},
    {sinWP1|sin29,"WP129","Flame Scythe",{107,110,155,158},20,0,{257,277},18,130,219,0,100,{0,0},{0,0},4,103,3500000,{135,155}},
    {sinWP1|sin30,"WP130","Verus Scythe",{120,123,168,171},20,0,{270,290},18,140,226,0,100,{0,0},{0,0},4,103,3500000,{135,155}},
    {sinWP1|sin31,"WP131","Abyssal Scythe",{146,149,194,197},21,0,{283,303},19,165,233,0,110,{0,0},{0,0},5,115,2550000,{240,258}},
    {sinWP1|sin32,"WP132","Verthex Scythe",{181,184,231,234},21,0,{296,316},19,172,240,0,115,{0,0},{0,0},5,115,2550000,{240,258}},
};
inline bool IsAdded(DWORD code)
{
    for (const auto& row : Added) if (row.code == code) return true;
    return false;
}
}
