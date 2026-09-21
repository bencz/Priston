#include "game/items/potions/potions.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
    { sinPM1 | sin01, "Small  Mana Potion", "PM101", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pm101", 0, SIN_SOUND_POTION },
    { sinPM1 | sin02, "Middle Mana Potion", "PM102", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pm101", 0, SIN_SOUND_POTION },
    { sinPM1 | sin03, "High   Mana Potion", "PM103", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pm101", 0, SIN_SOUND_POTION },
    { sinPM1 | sin04, "Greate Mana Potion", "PM104", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pm101", 0, SIN_SOUND_POTION },
    { sinPL1 | sin01, "Small  Life Potion", "PL101", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pl101", 0, SIN_SOUND_POTION },
    { sinPL1 | sin02, "Middle Life Potion", "PL102", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pl101", 0, SIN_SOUND_POTION },
    { sinPL1 | sin03, "High   Life Potion", "PL103", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pl101", 0, SIN_SOUND_POTION },
    { sinPL1 | sin04, "Greate Life Potion", "PL104", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pl101", 0, SIN_SOUND_POTION },
    { sinPS1 | sin01, "Small  Stamina Potion", "PS101", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "ps101", 0, SIN_SOUND_POTION },
    { sinPS1 | sin02, "Middle Stamina Potion", "PS102", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "ps101", 0, SIN_SOUND_POTION },
    { sinPS1 | sin03, "High   Stamina Potion", "PS103", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "ps101", 0, SIN_SOUND_POTION },
    { sinPS1 | sin04, "Greate Stamina Potion", "PS104", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "ps101", 0, SIN_SOUND_POTION },
};
}

CatalogView GetPotions() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
