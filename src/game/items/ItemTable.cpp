#include "game/items/sinItem.h"
#include "catalog/Weapons.h"
#include "catalog/Armors.h"
#include "catalog/Robes.h"
#include "catalog/Equipment.h"
#include "catalog/Accessories.h"
#include "catalog/Consumables.h"
#include "catalog/Crafting.h"
#include "catalog/SpecialItems.h"
#include "catalog/Currency.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <iterator>
#include <string>
#include <unordered_map>

// Native mutable storage shared by inventory, equipment and both roles.
sITEM sItem[MAX_ITEM] = {};

namespace Priston::Items
{
namespace
{
struct ItemIndex
{
    std::unordered_map<unsigned int, int> codes;
    std::unordered_map<std::string, int> categories;
    bool built = false;
};

ItemIndex &Index()
{
    static ItemIndex index;
    return index;
}

bool AsciiCategoryKey(const char *category, std::string &key)
{
    key.clear();
    for (; *category; ++category)
    {
        const auto byte = static_cast<unsigned char>(*category);
        if (byte >= 0x80)
            return false;
        key.push_back(static_cast<char>(std::toupper(byte)));
    }
    return true;
}

void BuildIndex(std::size_t count)
{
    ItemIndex &index = Index();
    std::string key;
    for (std::size_t item = 0; item < count; ++item)
    {
        index.codes.emplace(sItem[item].CODE, static_cast<int>(item));
        if (AsciiCategoryKey(sItem[item].LastCategory, key))
            index.categories.emplace(key, static_cast<int>(item));
    }
    index.built = true;
}
}

bool InitializeItemTable()
{
    // Function-static initialization is once-only. It cannot overwrite cached
    // surfaces or item instance data when called again after startup.
    static const bool initialized = [] {
        const ItemCategory categories[] = {
            Weapons(), Armors(), Robes(), Equipment(), Accessories(),
            Consumables(), Crafting(), SpecialItems(), Currency()
        };
        std::size_t count = 0;
        for (const auto category : categories)
        {
            if (category.count > std::size(sItem) - count)
            {
                std::fputs("Item catalogue exceeds MAX_ITEM; no entries were installed.\n", stderr);
                return false;
            }
            count += category.count;
        }
        auto* output = std::begin(sItem);
        for (const auto category : categories)
            output = std::copy_n(category.data, category.count, output);
        BuildIndex(std::size(sItem));
        // Gold remains after all equipment: server validation stops at Gold.
        return true;
    }();
    return initialized;
}

int ItemIndexFromCode(unsigned int code)
{
    const ItemIndex &index = Index();
    if (index.built)
    {
        const auto found = index.codes.find(code);
        return found == index.codes.end() ? -1 : found->second;
    }
    for (int item = 0; item < MAX_ITEM; ++item)
        if (sItem[item].CODE == code)
            return item;
    return -1;
}

int ItemIndexFromCategory(const char *category)
{
    const ItemIndex &index = Index();
    std::string key;
    if (index.built && AsciiCategoryKey(category, key))
    {
        const auto found = index.categories.find(key);
        return found == index.categories.end() ? -1 : found->second;
    }
    for (int item = 0; item < MAX_ITEM; ++item)
        if (lstrcmpi(category, sItem[item].LastCategory) == 0)
            return item;
    return -1;
}

char *ItemDisplayName(unsigned int code, char *name)
{
    const auto ascii = [](const char *text) {
        for (; *text; ++text)
            if (static_cast<unsigned char>(*text) >= 0x80) return false;
        return true;
    };
    if (!name || ascii(name))
        return name;
    for (auto &entry : sItem)
        if (code && entry.CODE == code && entry.ItemNameIndex[0] && ascii(entry.ItemNameIndex))
            return entry.ItemNameIndex;
    return name;
}
}
