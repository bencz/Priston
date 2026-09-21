#include "game/items/boots/boots.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
    { sinDB1 | sin01, "Leather Boots", "DB101", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db101", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin02, "Elven Boots", "DB102", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db102", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin03, "Steel Boots", "DB103", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db103", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin04, "Long Boots", "DB104", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db104", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin05, "Chain Boots", "DB105", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db105", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin06, "Plated Boots", "DB106", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db106", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin07, "Brass Boots", "DB107", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db107", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin08, "War Boots", "DB108", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db108", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin09, "Metal Boots", "DB109", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db109", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin10, "Chaos Boots", "DB110", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db110", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin11, "Holy Boots", "DB111", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db111", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin12, "Spiked Boots", "DB112", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db112", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin13, "Grand Boots", "DB113", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db113", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin14, "Winged Boots", "DB114", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db114", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin15, "Titan Boots", "DB115", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db115", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin16, "Saint Boots", "DB116", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db116", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin17, "Wyvern Boots", "DB117", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db117", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin18, "Rune Boots", "DB118", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db118", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin19, "Royal Boots", "DB119", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db119", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin20, "Dragon Boots", "DB120", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db120", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin21, "Inferno Boots", "DB121", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db121", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin22, "Phoenix Boots", "DB122", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db122", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin23, "Frenzy Boots", "DB123", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db123", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin30, "Mokova Boots ", "DB130", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db130", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin31, "Speed Boots(7일)", "DB131", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db131", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin32, "Speed Boots(30일)", "DB132", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db132", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin33, "Speed Boots(1일)", "DB133", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db133", 0, SIN_SOUND_BOOTS },
    { sinDB1 | sin34, "Speed Boots(1시간)", "DB134", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db134", 0, SIN_SOUND_BOOTS },
};
}

CatalogView GetBoots() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
