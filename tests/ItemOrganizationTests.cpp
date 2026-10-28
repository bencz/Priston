#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "game/actors/playmodel.h"
#include "WikiItemFixtures.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <set>
#include <stdexcept>
#include <vector>

namespace
{
// Native structures are copied by existing inventory/packet consumers. These
// checks describe the current 64-bit runtime, not a new disk/wire format.
static_assert(sizeof(sITEM_CREATE) == 16 && sizeof(sITEM_SPECIAL) == 220);
static_assert(sizeof(sITEMINFO) == 532 && sizeof(sITEM) == 800);
static_assert(sizeof(sITEMPRICE) == 12 && sizeof(sITEMREQUIRE) == 24);
static_assert(offsetof(sITEMINFO, CODE) == 24 && offsetof(sITEMINFO, JobItem) == 248);
static_assert(offsetof(sITEMINFO, ItemKindCode) == 468 && offsetof(sITEMINFO, dwTemp) == 496);
static_assert(offsetof(sITEM, lpItem) == 224 && offsetof(sITEM, lpTempItem) == 256 && offsetof(sITEM, sItemInfo) == 264);
void RequireItem(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}

// Hash authored fields, not native padding/pointers. Sorting row hashes makes
// the fixture independent of runtime indices, while retaining duplicate rows.
constexpr std::uint64_t HashSeed = 14695981039346656037ull;
constexpr std::uint64_t HashPrime = 1099511628211ull;
void HashWord(std::uint64_t& hash, std::uint64_t value)
{
    for (int byte = 0; byte != 8; ++byte)
    {
        hash = (hash ^ (value & 255)) * HashPrime;
        value >>= 8;
    }
}
template<std::size_t N> void HashText(std::uint64_t& hash, const char (&value)[N])
{
    for (const unsigned char byte : value) hash = (hash ^ byte) * HashPrime;
}
std::uint64_t RowHash(const sITEM& item)
{
    std::uint64_t hash = HashSeed;
    HashWord(hash, item.CODE);
    HashText(hash, item.ItemNameIndex);
    HashText(hash, item.LastCategory);
    HashWord(hash, item.w); HashWord(hash, item.h);
    HashText(hash, item.ItemFilePath);
    HashWord(hash, item.Class);
    HashText(hash, item.DorpItem);
    HashWord(hash, item.SetModelPosi);
    HashWord(hash, item.SoundIndex); HashWord(hash, item.WeaponClass);
    return hash;
}
std::uint64_t ContentHash()
{
    std::vector<std::uint64_t> rows;
    for (const auto& item : sItem)
        if (item.CODE && !WikiItemFixtures::IsAdded(item.CODE)) rows.push_back(RowHash(item));
    std::sort(rows.begin(), rows.end());
    std::uint64_t hash = HashSeed;
    for (const auto row : rows) HashWord(hash, row);
    return hash;
}

std::uint64_t ExistingAppearanceHash()
{
    constexpr int OriginalClassRows = 8;
    std::set<DWORD> codes;
    for (const auto& item : sItem)
    {
        const auto family = item.CODE & sinITEM_MASK2;
        if ((family == sinDA1 || family == sinDA2) && !WikiItemFixtures::IsAdded(item.CODE)) codes.insert(item.CODE);
    }
    std::uint64_t hash = HashSeed;
    for (DWORD code : codes)
        for (int row = 0; row < OriginalClassRows; ++row)
        {
            if (((code & sinITEM_MASK2) == sinDA1) != (row < 6)) continue;
            const int slot = (code & sinITEM_MASK3) >> 8;
            for (int comic = 0; comic < 2; ++comic)
            {
                const char* name = comic ? szArmorNumFile_Comic[row][slot] : szArmorNumFile[row][slot];
                RequireItem(name != nullptr, "Missing body descriptor");
                HashWord(hash, code); HashWord(hash, row); HashWord(hash, comic);
                do { hash = (hash ^ static_cast<unsigned char>(*name)) * HashPrime; } while (*name++);
            }
        }
    return hash;
}
}

int RunItemOrganizationTests(bool dump)
{
    if (dump)
    {
        std::cout << "ContentHash=" << ContentHash() << '\n';
#define ITEM_SIZE(T) std::cout << #T << '=' << sizeof(T) << '\n'
#define ITEM_OFFSET(T, F) std::cout << #T "." #F << '=' << offsetof(T, F) << '\n'
        ITEM_SIZE(sITEM_CREATE); ITEM_SIZE(sITEM_SPECIAL); ITEM_SIZE(sITEMINFO);
        ITEM_SIZE(sITEM); ITEM_SIZE(sITEMPRICE); ITEM_SIZE(sITEMREQUIRE); ITEM_SIZE(cITEM);
        ITEM_OFFSET(sITEMINFO, CODE); ITEM_OFFSET(sITEMINFO, JobItem);
        ITEM_OFFSET(sITEMINFO, ItemKindCode); ITEM_OFFSET(sITEMINFO, dwTemp);
        ITEM_OFFSET(sITEM, lpItem); ITEM_OFFSET(sITEM, lpTempItem); ITEM_OFFSET(sITEM, sItemInfo);
#undef ITEM_SIZE
#undef ITEM_OFFSET
        return 0;
    }

    // Golden value measured from the complete authored catalogue before moving
    // entries. Intentional content changes must update this fixture explicitly.
#ifdef _MSC_VER
    // Baseline MSVC build uses execution code page 1252 for narrow strings.
    constexpr std::uint64_t ExpectedContentHash = 14585367155681021949ull;
#else
    constexpr std::uint64_t ExpectedContentHash = 5171418739012123939ull;
#endif
    RequireItem(ContentHash() == ExpectedContentHash, "Item metadata changed during organization");
    // 784 CODE/class/normal-comic mappings measured before direct indexing.
    // Only explicitly added registrations are excluded.
    RequireItem(ExistingAppearanceHash() == 10946815715378559541ull,
        "Existing armor, robe or costume appearance changed during table reindexing");
    int count = 0;
    std::set<DWORD> completedFamilies;
    DWORD previousFamily = 0;
    bool tail = false;
    for (int index = 0; index < MAX_ITEM; ++index)
    {
        const auto& item = sItem[index];
        if (!item.CODE)
        {
            tail = true;
            static const sITEM empty{};
            RequireItem(std::memcmp(&item, &empty, sizeof(item)) == 0, "Catalogue tail is not zero initialized");
            continue;
        }
        RequireItem(!tail, "Hole in the active catalogue");
        ++count;
        const DWORD family = item.CODE & sinITEM_MASK2;
        if (family != previousFamily)
        {
            RequireItem(completedFamilies.insert(family).second, "Item family is split across catalogue blocks");
            previousFamily = family;
        }
        const int resolved = GetSinItemNumFromCode(item.CODE);
        RequireItem(resolved >= 0 && RowHash(sItem[resolved]) == RowHash(item), "CODE lookup changed item data");
        RequireItem(item.sItemInfo.CODE == 0 && !item.lpTempItem && !item.lpItem,
            "Catalogue starts with unexpected mutable item or resource state");
    }
    RequireItem(count == 979 + WikiItemFixtures::AddedCount, "Item registrations were added or lost");
    for (const auto& expected : ArmorFixtures::Added)
    {
        const int index = GetSinItemNumFromCode(expected.code);
        RequireItem(index >= 0, "Restored armor is missing");
        const auto& item = sItem[index];
        RequireItem(std::strcmp(item.LastCategory, expected.category) == 0 &&
            std::strcmp(item.ItemNameIndex, expected.name) == 0 &&
            lstrcmpi(item.DorpItem, expected.category) == 0 &&
            std::strcmp(item.ItemFilePath, "Defense") == 0 &&
            item.w == ITEMSIZE * 3 && item.h == ITEMSIZE * 4 &&
            item.Class == ITEM_CLASS_ARMOR && item.SetModelPosi == INVENTORY_POS_ARMOR &&
            item.SoundIndex == SIN_SOUND_ARMOR && item.WeaponClass == 0,
            "Restored armor metadata differs");
    }
    for (std::size_t i = 0; i < std::size(RobeFixtures::Added); ++i)
    {
        const int slot = (RobeFixtures::Added[i].code & sinITEM_MASK3) >> 8;
        for (int row : {6, 7})
        {
            char expected[32];
            std::snprintf(expected, sizeof(expected), "%s%03d.ini", row == 6 ? "mC" : "mD", 25 + static_cast<int>(i));
            RequireItem(std::strcmp(szArmorNumFile[row][slot], expected) == 0 &&
                std::strcmp(szArmorNumFile_Comic[row][slot], expected) == 0,
                "New robe uses another tier or a costume descriptor");
        }
    }
    sItem[0].sItemInfo.Price = 12345;
    RequireItem(Priston::Items::InitializeItemTable() && sItem[0].sItemInfo.Price == 12345,
        "Repeated catalogue initialization overwrote mutable item state");
    sItem[0].sItemInfo.Price = 0;
    RequireItem(sItem[count - 2].CODE == (sinGG1 | sin01) && sItem[count - 1].CODE == (sinGG1 | sin02),
        "Gold must follow all equipment: server equipment validation uses it as a terminator");
    RequireItem(GetSinItemNumFromCode(sinDA1 | sin22) >= 0 && GetSinItemNumFromCode(sinGP1 | sin01) >= 0,
        "Dragon armor or Hopy crystal disappeared");
    const int slot = (sin22 & sinITEM_MASK3) >> 8;
    const char* dragon[] = {"A022.ini", "B022.ini", "C022.ini", "D022.ini", "mA022.ini", "mB022.ini"};
    for (int row = 0; row != 6; ++row)
    {
        RequireItem(std::strcmp(szArmorNumFile[row][slot], dragon[row]) == 0, "Dragon normal body mapping");
        RequireItem(std::strcmp(szArmorNumFile_Comic[row][slot], dragon[row]) == 0, "Dragon comic body mapping");
    }
    RequireItem(std::strcmp(szArmorNumFile[6][slot], "mC001.ini") == 0 &&
        std::strcmp(szArmorNumFile[7][slot], "mD001.ini") == 0, "Robe body mapping was changed");
    std::cout << "Item organization: 979 original rows preserved, " << WikiItemFixtures::AddedCount
              << " additions, runtime lookups and body tables passed.\n";
    return 0;
}
