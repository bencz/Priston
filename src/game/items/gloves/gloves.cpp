#include "game/items/gloves/gloves.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
    { sinDG1 | sin01, "Leather Gloves", "DG101", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg101", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin02, "Leather Half Gauntlets", "DG102", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg102", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin03, "Steel Half Gauntlets", "DG103", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg103", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin04, "Clamshell Gauntlets", "DG104", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg104", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin05, "Finger Gauntlets", "DG105", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg105", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin06, "Gothic Mitten Gauntlets", "DG106", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg106", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin07, "War Gauntlets", "DG107", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg107", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin08, "Metal Gauntlets", "DG108", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg108", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin09, "Holy Gauntlets", "DG109", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg109", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin10, "Great Gauntlets", "DG110", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg110", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin11, "Brass Gauntlets", "DG111", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg111", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin12, "Giant Gauntlets", "DG112", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg112", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin13, "Titan Gauntlets", "DG113", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg113", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin14, "Grand Gauntlets", "DG114", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg114", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin15, "Ivory Gauntlets", "DG115", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg115", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin16, "Saint Gauntlets", "DG116", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg116", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin17, "Diamond Gauntlets", "DG117", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg117", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin18, "Angel Gauntlets", "DG118", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg118", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin19, "Relic Gauntlets", "DG119", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg119", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin20, "Dragon Gauntlets", "DG120", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg120", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin21, "INferno Gauntlets", "DG121", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg121", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin22, "Phoenix Gauntlets", "DG122", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg122", 0, SIN_SOUND_GLOVES },
    { sinDG1 | sin23, "Frenzy Gauntlets", "DG123", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg123", 0, SIN_SOUND_GLOVES },
};
}

CatalogView GetGloves() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
