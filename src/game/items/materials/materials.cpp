#include "game/items/materials/materials.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
    { sinMA1 | sin01, "유리병           ", "MA101", ITEMSIZE * 2, ITEMSIZE * 2, "Make", ITEM_CLASS_QUEST, "MA101", 0, SIN_SOUND_MAGICIAL },
    { sinMA2 | sin01, "벌꿀             ", "MA201", ITEMSIZE * 1, ITEMSIZE * 1, "Make", ITEM_CLASS_QUEST, "MA201", 0, SIN_SOUND_POTION },
    { sinMA2 | sin02, "검은기름         ", "MA202", ITEMSIZE * 1, ITEMSIZE * 1, "Make", ITEM_CLASS_QUEST, "MA202", 0, SIN_SOUND_POTION },
    { sinPR1 | sin01, "보라빛 광석", "PR101", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR101", 0, SIN_SOUND_SHELTOM },
    { sinPR1 | sin02, "은빛 광석", "PR102", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR102", 0, SIN_SOUND_SHELTOM },
    { sinPR1 | sin03, "금빛 광석", "PR103", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR103", 0, SIN_SOUND_SHELTOM },
    { sinPR1 | sin04, "하늘빛 광석", "PR104", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR104", 0, SIN_SOUND_SHELTOM },
    { sinPR1 | sin05, "남빛 광석", "PR105", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR105", 0, SIN_SOUND_SHELTOM },
    { sinPR1 | sin06, "주황빛 광석", "PR106", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR106", 0, SIN_SOUND_SHELTOM },
    { sinPR1 | sin07, "붉은빛 광석", "PR107", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR107", 0, SIN_SOUND_SHELTOM },
    { sinPR1 | sin08, "초록빛 광석", "PR108", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR108", 0, SIN_SOUND_SHELTOM },
    { sinPR2 | sin01, "보라빛 수정", "PR201", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR201", 0, SIN_SOUND_SHELTOM },
    { sinPR2 | sin02, "은빛 수정", "PR202", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR202", 0, SIN_SOUND_SHELTOM },
    { sinPR2 | sin03, "금빛 수정", "PR203", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR203", 0, SIN_SOUND_SHELTOM },
    { sinPR2 | sin04, "하늘빛 수정", "PR204", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR204", 0, SIN_SOUND_SHELTOM },
    { sinPR2 | sin05, "남빛 수정", "PR205", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR205", 0, SIN_SOUND_SHELTOM },
    { sinPR2 | sin06, "주황빛 수정", "PR206", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR206", 0, SIN_SOUND_SHELTOM },
    { sinPR2 | sin07, "붉은빛 수정", "PR207", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR207", 0, SIN_SOUND_SHELTOM },
    { sinPR2 | sin08, "초록빛 수정", "PR208", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR208", 0, SIN_SOUND_SHELTOM },
    { sinPR2 | sin09, "눈의 결정", "PR209", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR209", 0, SIN_SOUND_SHELTOM }, // 장별
    { sinPR2 | sin10, "스노우플라워", "PR210", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR210", 0, SIN_SOUND_SHELTOM }, // 장별
    { sinPR2 | sin11, "하얀 눈물", "PR211", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR211", 0, SIN_SOUND_SHELTOM }, // 장별
    { sinPR2 | sin12, "녹슨 수정", "PR212", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR212", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
    { sinPR2 | sin13, "원석 조각", "PR213", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR213", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
    { sinPR2 | sin14, "검은빛 수정", "PR214", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR214", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
};
}

CatalogView GetMaterials() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
