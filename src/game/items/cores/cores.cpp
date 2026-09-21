#include "game/items/cores/cores.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
    { sinEC1 | sin01, "리카르텐 귀환", "EC101", ITEMSIZE * 2, ITEMSIZE * 1, "Potion", ITEM_CLASS_ECORE, "ec101", 0, SIN_SOUND_Armlet },
    { sinEC1 | sin02, "네비스코 귀환", "EC102", ITEMSIZE * 2, ITEMSIZE * 1, "Potion", ITEM_CLASS_ECORE, "ec102", 0, SIN_SOUND_Armlet },
    { sinEC1 | sin03, "루이넨   귀환", "EC103", ITEMSIZE * 2, ITEMSIZE * 1, "Potion", ITEM_CLASS_ECORE, "ec102", 0, SIN_SOUND_Armlet },
    { sinEC1 | sin04, "필라이   귀환", "EC104", ITEMSIZE * 2, ITEMSIZE * 1, "Potion", ITEM_CLASS_ECORE, "ec102", 0, SIN_SOUND_Armlet },
    { sinEC1 | sin05, "유니온   코어", "EC105", ITEMSIZE * 2, ITEMSIZE * 1, "Potion", ITEM_CLASS_ECORE, "ec102", 0, SIN_SOUND_Armlet },
};
}

CatalogView GetCores() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
