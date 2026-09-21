#include "game/items/recipes/recipes.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
    { sinWR1 | sin01, "잊혀진 무기 제작서", "WR101", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "WR101", 0, SIN_SOUND_SHELTOM },
    { sinWR1 | sin02, "고대의 무기 제작서", "WR102", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "WR102", 0, SIN_SOUND_SHELTOM },
    { sinWR1 | sin03, "대지의 무기 제작서", "WR103", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "WR103", 0, SIN_SOUND_SHELTOM },
    { sinWR1 | sin04, "어둠의 무기 제작서", "WR104", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "WR104", 0, SIN_SOUND_SHELTOM },
    { sinWR1 | sin05, "화염의 무기 제작서", "WR105", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "WR105", 0, SIN_SOUND_SHELTOM },
    { sinWR1 | sin06, "바람의 무기 제작서", "WR106", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "WR106", 0, SIN_SOUND_SHELTOM },
    { sinWR1 | sin07, "태양의 무기 제작서", "WR107", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "WR107", 0, SIN_SOUND_SHELTOM },
    { sinWR1 | sin08, "광포한 무기 제작서", "WR108", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "WR108", 0, SIN_SOUND_SHELTOM },
    { sinWR1 | sin09, "천상의 무기 제작서", "WR109", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "WR109", 0, SIN_SOUND_SHELTOM },
    { sinDR1 | sin01, "잊혀진 방어구 제작서", "DR101", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "DR101", 0, SIN_SOUND_SHELTOM },
    { sinDR1 | sin02, "고대의 방어구 제작서", "DR102", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "DR102", 0, SIN_SOUND_SHELTOM },
    { sinDR1 | sin03, "대지의 방어구 제작서", "DR103", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "DR103", 0, SIN_SOUND_SHELTOM },
    { sinDR1 | sin04, "어둠의 방어구 제작서", "DR104", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "DR104", 0, SIN_SOUND_SHELTOM },
    { sinDR1 | sin05, "화염의 방어구 제작서", "DR105", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "DR105", 0, SIN_SOUND_SHELTOM },
    { sinDR1 | sin06, "바람의 방어구 제작서", "DR106", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "DR106", 0, SIN_SOUND_SHELTOM },
    { sinDR1 | sin07, "태양의 방어구 제작서", "DR107", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "DR107", 0, SIN_SOUND_SHELTOM },
    { sinDR1 | sin08, "광포한 방어구 제작서", "DR108", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "DR108", 0, SIN_SOUND_SHELTOM },
    { sinDR1 | sin09, "천상의 방어구 제작서", "DR109", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "DR109", 0, SIN_SOUND_SHELTOM },
    { sinDR1 | sin10, "포설의 제작서", "DR110", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "DR110", 0, SIN_SOUND_SHELTOM }, // 장별
    { sinDR1 | sin11, "기억의 제작서", "DR111", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "DR111", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
};
}

CatalogView GetRecipes() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
