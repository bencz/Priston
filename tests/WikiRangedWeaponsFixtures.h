#pragma once

#include "game/items/ItemConstants.h"
#include <array>

namespace WikiRangedWeaponsFixtures
{
struct Identity { DWORD code; const char* category; };
inline constexpr std::array<Identity, 21> Added{{
    {sinWS1 | sin27, "WS127"}, {sinWS1 | sin28, "WS128"},
    {sinWS1 | sin29, "WS129"}, {sinWS1 | sin30, "WS130"},
    {sinWS1 | sin31, "WS131"}, {sinWS1 | sin32, "WS132"},
    {sinWS1 | sin33, "WS133"},
    {sinWT1 | sin26, "WT126"}, {sinWT1 | sin27, "WT127"},
    {sinWT1 | sin28, "WT128"}, {sinWT1 | sin29, "WT129"},
    {sinWT1 | sin30, "WT130"}, {sinWT1 | sin31, "WT131"},
    {sinWT1 | sin32, "WT132"},
    {sinWC1 | sin25, "WC125"}, {sinWC1 | sin26, "WC126"},
    {sinWC1 | sin27, "WC127"}, {sinWC1 | sin28, "WC128"},
    {sinWC1 | sin29, "WC129"}, {sinWC1 | sin30, "WC130"},
    {sinWC1 | sin31, "WC131"}
}};
}
