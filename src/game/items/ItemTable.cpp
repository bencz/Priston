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
#include <cstdio>
#include <iterator>

// Native mutable storage shared by inventory, equipment and both roles.
sITEM sItem[MAX_ITEM] = {};

namespace Priston::Items
{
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
        // Gold remains after all equipment: server validation stops at Gold.
        return true;
    }();
    return initialized;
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
