#include "game/items/ItemCatalog.h"
#include "game/items/ItemRegistry.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

#include "game/items/axes/axes.h"
#include "game/items/claws/claws.h"
#include "game/items/hammers/hammers.h"
#include "game/items/staffs/staffs.h"
#include "game/items/spears/spears.h"
#include "game/items/bows/bows.h"
#include "game/items/swords/swords.h"
#include "game/items/javelins/javelins.h"
#include "game/items/amulets/amulets.h"
#include "game/items/bracelets/bracelets.h"
#include "game/items/orbs/orbs.h"
#include "game/items/rings/rings.h"
#include "game/items/sheltoms/sheltoms.h"
#include "game/items/forces/forces.h"
#include "game/items/armors/armors.h"
#include "game/items/robes/robes.h"
#include "game/items/boots/boots.h"
#include "game/items/gloves/gloves.h"
#include "game/items/shields/shields.h"
#include "game/items/potions/potions.h"
#include "game/items/cores/cores.h"
#include "game/items/quests/quests.h"
#include "game/items/events/events.h"
#include "game/items/materials/materials.h"
#include "game/items/crystals/crystals.h"
#include "game/items/premium/premium.h"
#include "game/items/runes/runes.h"
#include "game/items/recipes/recipes.h"
#include "game/items/currency/currency.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

sITEM sItem[MAX_ITEM]{};

namespace Priston::Items
{
namespace
{
const ItemRegistry<MAX_ITEM>& Registry() noexcept
{
    static const auto registry = [] {
        const CatalogView categories[] = {
            GetAxes(),
            GetClaws(),
            GetHammers(),
            GetStaffs(),
            GetSpears(),
            GetBows(),
            GetSwords(),
            GetJavelins(),
            GetAmulets(),
            GetBracelets(),
            GetOrbs(),
            GetRings(),
            GetSheltoms(),
            GetForces(),
            GetArmors(),
            GetRobes(),
            GetBoots(),
            GetGloves(),
            GetShields(),
            GetPotions(),
            GetCores(),
            GetQuests(),
            GetEvents(),
            GetMaterials(),
            GetCrystals(),
            GetPremium(),
            GetRunes(),
            GetRecipes(),
            GetCurrency(),
        };
        ItemRegistry<MAX_ITEM> result;
        if (!result.Build(categories, sizeof(categories) / sizeof(categories[0])))
        {
            std::fputs("Invalid item catalogue: identity, string bounds or capacity\n", stderr);
            std::abort();
        }
        return result;
    }();
    return registry;
}
}

std::size_t ItemCatalogCount() noexcept { return Registry().Count(); }
int FindItemIndex(std::uint32_t code) noexcept { return Registry().Find(code); }
int FindItemIndex(std::string_view category) noexcept { return Registry().Find(category); }

bool BuildItemCatalog(sITEM* destination, std::size_t capacity) noexcept
{
    const auto& registry = Registry();
    if (!destination || capacity < registry.Count())
        return false;
    for (std::size_t i = 0; i < capacity; ++i)
        if (destination[i].CODE) return false;
    for (std::size_t i = 0; i < registry.Count(); ++i)
    {
        auto& item = destination[i];
        const auto& definition = *registry.At(i);
        item.CODE = definition.code;
        std::memcpy(item.ItemNameIndex, definition.name, sizeof(item.ItemNameIndex));
        std::memcpy(item.LastCategory, definition.category, sizeof(item.LastCategory));
        item.w = definition.width;
        item.h = definition.height;
        std::memcpy(item.ItemFilePath, definition.directory, sizeof(item.ItemFilePath));
        item.Class = definition.itemClass;
        std::memcpy(item.DorpItem, definition.dropModel, sizeof(item.DorpItem));
        item.SetModelPosi = definition.equipPosition;
        item.SoundIndex = definition.sound;
        item.WeaponClass = definition.weaponClass;
    }
    return true;
}
}

// Legacy callers share the same indexed catalogue; unknown/zero codes are not
// items and return -1, never a zero-filled spare slot.
int GetSinItemNumFromCode(DWORD code)
{
    return Priston::Items::FindItemIndex(code);
}

namespace
{
// Providers contain constexpr data. Function-local initialization of Registry
// avoids cross-TU initialization order dependencies. No heap or GPU resources.
const bool catalogInitialized = [] {
    if (!Priston::Items::BuildItemCatalog(sItem, MAX_ITEM))
        std::abort();
    return true;
}();
}
