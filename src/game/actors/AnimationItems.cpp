#include "AnimationItems.h"

#include "common.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "smLib3d/ModelIndex.h"
#include "smLib3d/smType.h"

#include <array>
#include <cstdio>
#include <string_view>

namespace Priston::Game
{
namespace
{
static_assert(MAX_ITEM < UnavailableMotionItem, "Motion sentinels must remain outside the item catalogue");
// The supplied player assets index weapons in three family-ordered blocks.
// Counts describe that asset layout, NOT positions in the live item catalogue.
// Resolve each ordinal through the shared catalogue; do not copy sItem here.
struct WeaponFamily
{
    const char* category;
    unsigned counts[3];
};
constexpr WeaponFamily families[] = {
    {"WA1", {15, 16, 6}},
    {"WC1", {15, 15, 6}},
    {"WH1", {16, 16, 6}},
    {"WM1", {16, 16, 9}},
    {"WP1", {16, 16, 6}},
    {"WS1", {17, 16, 6}},
    {"WS2", {18, 18, 6}},
    {"WT1", {16, 15, 6}},
};
constexpr std::size_t ImportedWeaponCount = [] {
    std::size_t count = 0;
    for (const auto& family : families)
        for (const auto block : family.counts) count += block;
    return count;
}();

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
    for (int index = 0; index < MAX_ITEM; ++index)
        if (lstrcmpi(category, sItem[index].LastCategory) == 0) return index;
    return -1;
}

const std::array<std::uint16_t, ImportedWeaponCount>& WeaponIndices()
{
    static const auto indices = [] {
        std::array<std::uint16_t, ImportedWeaponCount> result{};
        std::size_t index = 0;
        for (unsigned block = 0; block < 3; ++block)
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
    const int index = GetSinItemNumFromCode(equippedCode);
    if (index < 0) return equippedCode;
    const auto& item = sItem[index];
    const int modelIndex = FindItemByCategory(item.DorpItem);
    if (modelIndex >= 0)
    {
        const auto& model = sItem[modelIndex];
        if ((model.CODE & sinITEM_MASK2) == (equippedCode & sinITEM_MASK2) &&
            model.Class == item.Class && model.WeaponClass == item.WeaponClass)
            return model.CODE;
    }
    return equippedCode;
}
}
