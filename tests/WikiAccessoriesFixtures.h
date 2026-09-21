#pragma once

#include "game/items/ItemConstants.h"
#include <array>

namespace WikiAccessoriesFixtures
{
struct Identity
{
    DWORD code;
    const char* category;
};
inline constexpr std::array<Identity, 24> Added{{
    {sinOA1 | sin23, "OA123"}, {sinOA1 | sin24, "OA124"},
    {sinOA1 | sin25, "OA125"}, {sinOA1 | sin26, "OA126"},
    {sinOA1 | sin29, "OA129"}, {sinOA1 | sin44, "OA144"},
    {sinOA2 | sin24, "OA224"}, {sinOA2 | sin25, "OA225"},
    {sinOA2 | sin26, "OA226"}, {sinOA2 | sin27, "OA227"},
    {sinOA2 | sin28, "OA228"}, {sinOA2 | sin29, "OA229"},
    {sinOA2 | sin30, "OA230"}, {sinOA2 | sin35, "OA252"},
    {sinOM1 | sin25, "OM125"},
    {sinOR1 | sin23, "OR123"}, {sinOR1 | sin24, "OR124"},
    {sinOR1 | sin25, "OR125"}, {sinOR1 | sin26, "OR126"},
    {sinOR1 | sin29, "OR129"}, {sinOR2 | sin48, "OR248"},
    {sinOS1 | sin15, "OS115"}, {sinOS1 | sin16, "OS116"},
    {sinOS1 | sin17, "OS117"}
}};
}
