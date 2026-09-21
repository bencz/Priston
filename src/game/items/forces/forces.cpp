#include "game/items/forces/forces.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
    { sinFO1 | sin01, "Lucidy Force", "FO101", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os101", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin02, "Sereno Force", "FO102", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os102", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin03, "Fadeo Force", "FO103", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os103", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin04, "Sparky Force", "FO104", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os104", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin05, "Raident Force", "FO105", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os105", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin06, "Transparo Force", "FO106", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os106", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin07, "Murky Force", "FO107", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os107", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin08, "Devine Force", "FO108", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os108", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin09, "Celesto Force", "FO109", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os109", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin10, "Mirage Force", "FO110", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os110", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin11, "Inferna Force", "FO111", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os111", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin12, "Enigma Force", "FO112", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os112", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin13, "Bellum Force", "FO113", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os113", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin14, "Ordo Force", "FO114", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os114", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin21, "Magic Lucidy Force", "FO121", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os101", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin22, "Magic Sereno Force", "FO122", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os102", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin23, "Magic Fadeo Force", "FO123", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os103", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin24, "Magic Sparky Force", "FO124", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os104", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin25, "Magic Raident Force", "FO125", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os105", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin26, "Magic Transparo Force", "FO126", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os106", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin27, "Magic Murky Force", "FO127", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os107", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin28, "Magic Devine Force", "FO128", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os108", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin29, "Magic Celesto Force", "FO129", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os109", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin30, "Magic Mirage Force", "FO130", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os110", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin31, "Magic Inferna Force", "FO131", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os111", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin32, "Magic Enigma Force", "FO132", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os112", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin33, "Magic Bellum Force", "FO133", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os113", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin34, "Magic Ordo Force", "FO134", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os114", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin35, "Magic Force(1H)", "FO135", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os135", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin36, "Magic Force(3H)", "FO136", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os136", 0, SIN_SOUND_SHELTOM },
    { sinFO1 | sin37, "Magic Force(1Day)", "FO137", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os137", 0, SIN_SOUND_SHELTOM },
};
}

CatalogView GetForces() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
