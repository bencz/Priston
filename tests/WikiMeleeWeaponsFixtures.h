#pragma once

#include "game/items/sinItem.h"

namespace WikiMeleeWeaponsFixtures
{
struct Item { DWORD code; const char* category; };
inline constexpr Item Added[] = {
    {sinWS2 | sin29, "WS229"}, {sinWS2 | sin30, "WS230"},
    {sinWS2 | sin31, "WS231"}, {sinWS2 | sin32, "WS232"},
    {sinWS2 | sin33, "WS233"}, {sinWS2 | sin34, "WS234"},
    {sinWS2 | sin35, "WS235"},
    {sinWA1 | sin26, "WA126"}, {sinWA1 | sin27, "WA127"},
    {sinWA1 | sin28, "WA128"}, {sinWA1 | sin29, "WA129"},
    {sinWA1 | sin30, "WA130"}, {sinWA1 | sin31, "WA131"},
    {sinWA1 | sin32, "WA132"},
    {sinWH1 | sin27, "WH127"}, {sinWH1 | sin28, "WH128"},
    {sinWH1 | sin29, "WH129"}, {sinWH1 | sin30, "WH130"},
    {sinWH1 | sin31, "WH131"}, {sinWH1 | sin32, "WH132"},
    {sinWH1 | sin33, "WH133"},
};
}
