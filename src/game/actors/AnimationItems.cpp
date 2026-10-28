#include "AnimationItems.h"

#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "assets/models/ModelIndex.h"
#include "assets/models/ModelMetadata.h"
#include "game/items/ItemTable.h"

#include <array>
#include <cstdio>
#include <string_view>

namespace Priston::Game
{
namespace
{
static_assert(MAX_ITEM < UnavailableMotionItem, "Motion sentinels must remain outside the item catalogue");
// Verified regular weapons occupy two family-ordered blocks in these assets.
// Some families have additional, unidentified references after their regular
// items, and a third unidentified block follows. None of these continue the
// content ordinals: e.g. 240 and 275 select one-hand sword/wand clips, NOT
// WS235/WM133. Keep unknown references unavailable so the existing
// family/handedness motion selection can handle newer weapons without
// manufacturing exact matches. The newer classes' families follow whole.
struct WeaponFamily
{
    const char* category;
    unsigned counts[2];
    unsigned unresolvedTail;
};
constexpr WeaponFamily families[] = {
    {"WA1", {15, 16}, 0},
    {"WC1", {15, 15}, 0},
    {"WH1", {16, 16}, 0},
    {"WM1", {16, 16}, 0},
    {"WP1", {16, 15}, 1},
    {"WS1", {17, 15}, 1},
    {"WS2", {18, 16}, 2},
    {"WT1", {16, 15}, 0},
};
constexpr std::size_t BlockWeaponCount = [] {
    std::size_t count = 0;
    for (const auto& family : families)
    {
        for (const auto block : family.counts) count += block;
        count += family.unresolvedTail;
    }
    return count;
}();
constexpr const char* wholeFamilies[] = {"WN1", "WD1", "WV1"};
static_assert(BlockWeaponCount <= WholeFamilyFirstReference, "Whole families overlap the block layout");
constexpr std::size_t ImportedWeaponCount = WholeFamilyFirstReference + std::size(wholeFamilies) * WholeFamilyLength;

int PlayerCatalog(const char* path)
{
    if (!path) return -1;
    std::string_view name(path);
    const auto separator = name.find_last_of("/\\");
    if (separator != std::string_view::npos) name.remove_prefix(separator + 1);
    if (name.size() != 9) return -1;
    char lower[9];
    for (unsigned i = 0; i < name.size(); ++i)
        lower[i] = name[i] >= 'A' && name[i] <= 'Z' ? name[i] + ('a' - 'A') : name[i];
    if (lower[0] != 'm' || lower[1] < '1' || lower[1] > '8' ||
        std::string_view(lower + 2, 7) != "bip.inx") return -1;
    return lower[1] - '1';
}

// INX contains no catalogue version. Identify the weapon-filter layout as well
// as the filename and record width. Frame/skill edits do not affect this hash.
constexpr std::uint32_t filterSignatures[] = {
    0x40f8eed0u, 0xb2cab567u, 0x779d5058u, 0x05db941du,
    0xb64af541u, 0x881e851bu, 0xfc1d31d0u, 0xeae0900fu,
};
std::uint32_t FilterSignature(const smMODELINFO& model)
{
    std::uint32_t hash = 2166136261u;
    const auto append = [&hash](std::uint32_t word) { hash = (hash ^ word) * 16777619u; };
    append(model.MotionCount);
    for (unsigned i = 0; i < model.MotionCount; ++i)
    {
        const auto& motion = model.MotionInfo[i];
        append(static_cast<std::uint32_t>(motion.ItemCodeCount));
        for (int j = 0; j < motion.ItemCodeCount; ++j) append(motion.ItemCodeList[j]);
    }
    return hash;
}

int FindItemByCategory(const char* category)
{
    return Priston::Items::ItemIndexFromCategory(category);
}

const std::array<std::uint16_t, ImportedWeaponCount>& WeaponIndices()
{
    static const auto indices = [] {
        std::array<std::uint16_t, ImportedWeaponCount> result{};
        result.fill(UnavailableMotionItem);
        std::size_t index = 0;
        for (unsigned block = 0; block < 2; ++block)
            for (const auto& family : families)
            {
                unsigned ordinal = 1;
                for (unsigned preceding = 0; preceding < block; ++preceding)
                    ordinal += family.counts[preceding];
                for (unsigned i = 0; i < family.counts[block]; ++i, ++ordinal)
                {
                    // Content ordinals are not numeric CODEs: sin26 and later
                    // are not contiguous with sin25. Resolve the authored name.
                    char category[16];
                    std::snprintf(category, sizeof(category), "%s%02u", family.category, ordinal);
                    const int runtimeIndex = FindItemByCategory(category);
                    result[index++] = runtimeIndex < 0 ? UnavailableMotionItem :
                        static_cast<std::uint16_t>(runtimeIndex);
                }
                if (block == 1) index += family.unresolvedTail;
            }
        index = WholeFamilyFirstReference;
        for (const auto* family : wholeFamilies)
            for (unsigned ordinal = 1; ordinal <= WholeFamilyLength; ++ordinal)
            {
                char category[16];
                std::snprintf(category, sizeof(category), "%s%02u", family, ordinal);
                const int runtimeIndex = FindItemByCategory(category);
                result[index++] = runtimeIndex < 0 ? UnavailableMotionItem :
                    static_cast<std::uint16_t>(runtimeIndex);
            }
        return result;
    }();
    return indices;
}
}

bool BindAnimationItems(const char* path, std::size_t fileSize, smMODELINFO& model)
{
    const int catalog = PlayerCatalog(path);
    if (catalog < 0) return true;
    if (fileSize != ModelIndex::LegacyFileSize104 || model.MotionCount > MOTION_INFO_MAX)
        return false;
    for (unsigned i = 0; i < model.MotionCount; ++i)
        if (model.MotionInfo[i].ItemCodeCount < -1 || model.MotionInfo[i].ItemCodeCount > MOTION_TOOL_MAX)
            return false;
    if (FilterSignature(model) != filterSignatures[catalog])
    {
        std::fprintf(stderr, "Unrecognized animation item layout: %s\n", path);
        return false;
    }
    const auto& indices = WeaponIndices();
    for (unsigned i = 0; i < model.MotionCount; ++i)
    {
        auto& motion = model.MotionInfo[i];
        for (int j = 0; j < motion.ItemCodeCount; ++j)
        {
            auto& reference = motion.ItemCodeList[j];
            if (reference != UnarmedMotionItem)
                reference = reference < indices.size() ? indices[reference] : UnavailableMotionItem;
        }
    }
    return true;
}

std::uint32_t AnimationWeaponCode(std::uint32_t equippedCode)
{
    if (!equippedCode) return equippedCode;
    const int index = GetSinItemNumFromCode(equippedCode);
    if (index < 0) return equippedCode;
    const sITEM* item = &sItem[index];
    const int modelIndex = FindItemByCategory(item->DorpItem);
    if (modelIndex >= 0)
    {
        const auto& model = sItem[modelIndex];
        if ((model.CODE & sinITEM_MASK2) == (equippedCode & sinITEM_MASK2) &&
            model.Class == item->Class && model.WeaponClass == item->WeaponClass)
            item = &model;
    }

    // New tiers absent from the authored regular-weapon ranges inherit the
    // preceding compatible tier's animation identity only. Do not randomly
    // include older special attack subtypes (e.g. WC105/WC108), or infer a
    // reference by extending the asset's item order. CODE ordering within a
    // family is independent of the current sItem[] assembly order and gaps.
    std::uint32_t precedingCode = 0;
    for (const auto reference : WeaponIndices())
    {
        if (reference >= MAX_ITEM) continue;
        const auto& candidate = sItem[reference];
        if (candidate.CODE == item->CODE) return item->CODE;
        if (candidate.CODE > precedingCode && candidate.CODE < item->CODE &&
            (candidate.CODE & sinITEM_MASK2) == (item->CODE & sinITEM_MASK2) &&
            candidate.Class == item->Class && candidate.WeaponClass == item->WeaponClass &&
            candidate.SetModelPosi == item->SetModelPosi)
            precedingCode = candidate.CODE;
    }
    return precedingCode ? precedingCode : item->CODE;
}
}
