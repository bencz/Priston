#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"
#include "game/items/ItemCode.h"
#include "game/items/ItemCatalog.h"
#include "game/items/ItemRegistry.h"
#include "game/items/armors/ArmorAppearance.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <unordered_set>
#include <vector>

namespace
{
void Require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}

void TestRegistryGrowth()
{
    using namespace Priston::Items;
    std::array<ItemDefinition, 120> definitions{};
    for (std::size_t i = 0; i < definitions.size(); ++i)
    {
        auto& item = definitions[i];
        item.code = 0x01010000u + static_cast<std::uint32_t>((i + 1) << 8);
        std::snprintf(item.category, sizeof(item.category), "T%04u", static_cast<unsigned>(i));
    }
    const CatalogView original[] = {{definitions.data(), 100}};
    ItemRegistry<120> registry;
    Require(registry.Build(original, 1) && registry.Count() == 100, "Initial registry failed");
    const CatalogView extended[] = {{definitions.data(), 100}, {definitions.data() + 100, 20}};
    Require(registry.Build(extended, 2) && registry.Count() == 120, "Automatic 20-item append failed");
    for (std::size_t i = 0; i < definitions.size(); ++i)
    {
        Require(registry.Find(definitions[i].code) == static_cast<int>(i), "Appended code lookup failed");
        Require(registry.Find(definitions[i].category) == static_cast<int>(i), "Appended name lookup failed");
        Require(registry.At(i) == &definitions[i], "Metadata order differs");
    }
    Require(!registry.At(120), "Out-of-range registry access accepted");
    Require(registry.Find(0xffffffffu) == -1, "Unknown code accepted by full registry");
    // Order is a derived property, never an identity embedded in a definition.
    const CatalogView reordered[] = {{definitions.data() + 100, 20}, {definitions.data(), 100}};
    Require(registry.Build(reordered, 2) && registry.Find(definitions[100].code) == 0 &&
        registry.Find(definitions[0].code) == 20, "Automatic category reorder failed");
    ItemRegistry<119> tooSmall;
    Require(!tooSmall.Build(extended, 2) && tooSmall.Count() == 0, "Overflow accepted");
    auto duplicate = definitions[0];
    const CatalogView duplicates[] = {{definitions.data(), 120}, {&duplicate, 1}};
    ItemRegistry<121> duplicateCheck;
    Require(!duplicateCheck.Build(duplicates, 2) && duplicateCheck.Count() == 0, "Duplicate identity accepted");
    duplicate.code = 0xdeadbeefu;
    duplicate.category[0] = 't';
    Require(!duplicateCheck.Build(duplicates, 2), "Case-insensitive duplicate accepted");
    duplicate = definitions[0];
    duplicate.code = 0;
    const CatalogView malformed[] = {{&duplicate, 1}};
    Require(!registry.Build(malformed, 1), "Zero code accepted");
    duplicate.code = 1;
    std::memset(duplicate.category, 'X', sizeof(duplicate.category));
    Require(!registry.Build(malformed, 1), "Unterminated category accepted");
    Require(!registry.Build(nullptr, 1) && registry.Count() == 0, "Null views accepted");
    const CatalogView nullEntries[] = {{nullptr, 1}};
    Require(!registry.Build(nullEntries, 1), "Null entries accepted");
    Require(registry.Build(nullptr, 0) && registry.Count() == 0, "Empty registry rejected");
    // These numeric keys collide in the registry's eight-bucket code table.
    std::array<ItemDefinition, 4> colliding = {
        ItemDefinition{1, "", "C1"}, ItemDefinition{18, "", "C2"},
        ItemDefinition{21, "", "C3"}, ItemDefinition{43, "", "C4"}};
    ItemRegistry<4> collisions;
    const CatalogView collisionView[] = {{colliding.data(), colliding.size()}};
    Require(collisions.Build(collisionView, 1), "Collision-chain build failed");
    for (std::size_t i = 0; i < colliding.size(); ++i)
        Require(collisions.Find(colliding[i].code) == static_cast<int>(i), "Hash collision aliased an item");
    Require(collisions.Find(53u) == -1, "Missing colliding key accepted");
}

// Hash fields explicitly, never native padding or pointer representations.
std::uint64_t MetadataHash(const sITEM* catalog, std::size_t count, bool originalOnly = false)
{
    std::uint64_t hash = 14695981039346656037ull;
    const auto byte = [&](unsigned char value) { hash = (hash ^ value) * 1099511628211ull; };
    const auto integer = [&](std::uint32_t value) {
        for (unsigned i = 0; i < 4; ++i) byte(static_cast<unsigned char>(value >> (8 * i)));
    };
    const auto string = [&](const char* value) {
        do { byte(static_cast<unsigned char>(*value)); } while (*value++);
    };
    std::vector<const sITEM*> sorted;
    for (std::size_t i = 0; i < count; ++i)
    {
        if (originalOnly && Priston::Items::ResolveArmorAppearance(catalog[i].CODE).assetNumber) continue;
        sorted.push_back(&catalog[i]);
    }
    std::sort(sorted.begin(), sorted.end(), [](auto* a, auto* b) { return a->CODE < b->CODE; });
    for (const auto* entry : sorted)
    {
        const auto& item = *entry;
        integer(item.CODE);
        string(item.ItemNameIndex);
        string(item.LastCategory);
        integer(item.w);
        integer(item.h);
        string(item.ItemFilePath);
        integer(item.Class);
        string(item.DorpItem);
        integer(item.SetModelPosi);
        integer(item.SoundIndex);
        integer(item.WeaponClass);
    }
    return hash;
}
}

int main()
{
    try
    {
        using namespace Priston::Items;
        TestRegistryGrowth();
        const auto count = ItemCatalogCount();
        auto fresh = std::make_unique<sITEM[]>(MAX_ITEM);
        Require(BuildItemCatalog(fresh.get(), MAX_ITEM), "Catalogue build failed");
        Require(!BuildItemCatalog(nullptr, MAX_ITEM), "Null destination accepted");
        Require(!BuildItemCatalog(fresh.get(), count - 1), "Short destination accepted");
        Require(!BuildItemCatalog(fresh.get(), MAX_ITEM), "Live catalogue overwritten");
        std::unordered_set<std::string> categories;
        std::unordered_set<std::uint32_t> codes;
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto& item = fresh[i];
            Require(item.CODE != 0, "Hole in generated catalogue indices");
            Require(codes.insert(item.CODE).second, "Duplicate numeric identity");
            Require(categories.insert(item.LastCategory).second, "Duplicate string identity");
            Require(FindItemIndex(item.CODE) == static_cast<int>(i), "Code lookup mismatch");
            Require(FindItemIndex(item.LastCategory) == static_cast<int>(i), "Category lookup mismatch");
            Require(item.lpItem == nullptr && item.lpTempItem == nullptr &&
                item.sItemInfo.CODE == 0 && item.Flag == 0 && item.ItemPosition == 0,
                "Catalogue initialized live inventory/resource state");
        }
        for (std::size_t i = count; i < MAX_ITEM; ++i)
            Require(fresh[i].CODE == 0, "Unused catalogue tail is not zero");
        const auto hash = MetadataHash(fresh.get(), count);
        Require(hash == MetadataHash(sItem, count), "Global catalogue differs");
        std::cout << "Catalogue entries=" << count << " hash=" << hash << '\n';
        Require(count == 986 && MetadataHash(fresh.get(), count, true) == 9690744913652202642ull,
            "Existing item metadata changed (order is intentionally ignored)");
        const char* newCodes[] = {"DA126", "DA127", "DA128", "DA129", "DA301", "DA302", "DA303", "DA304"};
        const unsigned newIds[] = {sin26, sin27, sin28, sin29, sin30, sin56, sin57, sin58};
        const char* prefixes[] = {"B", "A", "D", "C", "mB", "mA", "mD", "mC"};
        for (int tier = 0; tier < 8; ++tier)
        {
            const int index = FindItemIndex(newCodes[tier]);
            Require(index >= 0 && sItem[index].CODE == (sinDA1 | newIds[tier]), "Armor identity mismatch");
            const auto appearance = ResolveArmorAppearance(sItem[index].CODE);
            Require(appearance.assetNumber == 25 + tier, "New armor uses costume/legacy slot arithmetic");
            for (int job = 1; job <= 8; ++job)
            {
                char actual[32], expected[32];
                std::snprintf(expected, sizeof(expected), "%s%03d.ini", prefixes[job - 1], 25 + tier);
                Require(FormatArmorAsset(appearance, job, actual, sizeof(actual)) &&
                    std::strcmp(actual, expected) == 0, "Wrong equipped class model");
            }
        }
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto family = sItem[i].CODE & sinITEM_MASK2;
            const auto appearance = ResolveArmorAppearance(sItem[i].CODE);
            if ((family != sinDA1 && family != sinDA2) || appearance.assetNumber) continue;
            const int ordinal = (sItem[i].CODE & sinITEM_MASK3) >> 8;
            Require(appearance.legacySlot == (ordinal > 25 ? ordinal - 17 : ordinal),
                "Existing armor/robe/costume appearance changed");
        }
        char small[2];
        Require(!FormatArmorAsset({0, 25}, 1, small, sizeof(small)) && small[0] == 0,
            "Truncated model filename accepted");
        Require(!FormatArmorAsset({0, 25}, 0, small, sizeof(small)) &&
            !FormatArmorAsset({0, 25}, 9, small, sizeof(small)), "Invalid job accepted");
        Require(FindItemIndex(0u) == -1 && FindItemIndex(0xffffffffu) == -1,
            "Invalid CODE accepted");
        Require(FindItemIndex("") == -1 && FindItemIndex("not-an-item") == -1 &&
            FindItemIndex("DA12345678901234567890") == -1, "Invalid category accepted");
        Require(FindItemIndex("da125") == FindItemIndex("DA125"), "ASCII case folding failed");
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
