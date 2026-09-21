#include "game/items/shields/shields.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
    { sinDS1 | sin01, "Wood Shield", "DS101", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_SHIELDS, "ds101", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin02, "Targe", "DS102", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_SHIELDS, "ds102", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin03, "Steel Buckler", "DS103", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_SHIELDS, "ds103", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin04, "Kite Shield", "DS104", ITEMSIZE * 2, ITEMSIZE * 3, "Defense", ITEM_CLASS_SHIELDS, "ds104", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin05, "Tower Shield", "DS105", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds105", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin06, "Metalic Shield", "DS106", ITEMSIZE * 2, ITEMSIZE * 3, "Defense", ITEM_CLASS_SHIELDS, "ds106", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin07, "Scutum", "DS107", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds107", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin08, "Great Shield", "DS108", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds108", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin09, "Brass Shield", "DS109", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds109", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin10, "Claw Shield", "DS110", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds110", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin11, "Winged Shield", "DS111", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds111", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin12, "Spiked Shield", "DS112", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds112", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin13, "Grand Shield", "DS113", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds113", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin14, "Titan Shield", "DS114", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds114", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin15, "Gladiator Shield", "DS115", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds115", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin16, "Fury Shield", "DS116", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds116", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin17, "Titan Shield", "DS117", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds117", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin18, "Mystic Shield", "DS118", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds118", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin19, "Vampire Shield", "DS119", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds119", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin20, "Dragon Shield", "DS120", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds120", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin21, "Phoenix Shield", "DS121", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds121", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin22, "Dreadnaught Shield", "DS122", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds122", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
    { sinDS1 | sin23, "Inferno Shield", "DS123", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds123", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
};
}

CatalogView GetShields() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
