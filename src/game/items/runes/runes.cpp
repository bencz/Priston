#include "game/items/runes/runes.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
    { sinPR3 | sin01, "보라빛 룬(A)", "PR301", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR301", 0, SIN_SOUND_SHELTOM },
    { sinPR3 | sin02, "은빛 룬(A)", "PR302", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR302", 0, SIN_SOUND_SHELTOM },
    { sinPR3 | sin03, "금빛 룬(A)", "PR303", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR303", 0, SIN_SOUND_SHELTOM },
    { sinPR3 | sin04, "하늘빛 룬(A)", "PR304", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR304", 0, SIN_SOUND_SHELTOM },
    { sinPR3 | sin05, "남빛 룬(A)", "PR305", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR305", 0, SIN_SOUND_SHELTOM },
    { sinPR3 | sin06, "주황빛 룬(A)", "PR306", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR306", 0, SIN_SOUND_SHELTOM },
    { sinPR3 | sin07, "붉은빛 룬(A)", "PR307", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR307", 0, SIN_SOUND_SHELTOM },
    { sinPR3 | sin08, "초록빛 룬(A)", "PR308", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR308", 0, SIN_SOUND_SHELTOM },
    { sinPR3 | sin09, "스노우 룬(A)", "PR309", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR309", 0, SIN_SOUND_SHELTOM }, // 장별
    { sinPR3 | sin10, "플라워 룬(A)", "PR310", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR310", 0, SIN_SOUND_SHELTOM }, // 장별
    { sinPR3 | sin11, "화이트 룬(A)", "PR311", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR311", 0, SIN_SOUND_SHELTOM }, // 장별
    { sinPR3 | sin12, "일루젼 룬(A)", "PR312", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR312", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
    { sinPR3 | sin13, "아이디얼 룬(A)", "PR313", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR313", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
    { sinPR3 | sin14, "브레이크 룬(A)", "PR314", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR314", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
    { sinPR4 | sin01, "보라빛 룬(B)", "PR401", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR401", 0, SIN_SOUND_SHELTOM },
    { sinPR4 | sin02, "은빛 룬(B)", "PR402", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR402", 0, SIN_SOUND_SHELTOM },
    { sinPR4 | sin03, "금빛 룬(B)", "PR403", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR403", 0, SIN_SOUND_SHELTOM },
    { sinPR4 | sin04, "하늘빛 룬(B)", "PR404", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR404", 0, SIN_SOUND_SHELTOM },
    { sinPR4 | sin05, "남빛 룬(B)", "PR405", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR405", 0, SIN_SOUND_SHELTOM },
    { sinPR4 | sin06, "주황빛 룬(B)", "PR406", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR406", 0, SIN_SOUND_SHELTOM },
    { sinPR4 | sin07, "붉은빛 룬(B)", "PR407", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR407", 0, SIN_SOUND_SHELTOM },
    { sinPR4 | sin08, "초록빛 룬(B)", "PR408", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR408", 0, SIN_SOUND_SHELTOM },
    { sinPR4 | sin09, "스노우 룬(B)", "PR409", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR409", 0, SIN_SOUND_SHELTOM }, // 장별
    { sinPR4 | sin10, "플라워 룬(B)", "PR410", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR410", 0, SIN_SOUND_SHELTOM }, // 장별
    { sinPR4 | sin11, "화이트 룬(B)", "PR411", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR411", 0, SIN_SOUND_SHELTOM }, // 장별
    { sinPR4 | sin12, "일루젼 룬(B)", "PR412", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR412", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
    { sinPR4 | sin13, "아이디얼 룬(B)", "PR413", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR413", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
    { sinPR4 | sin14, "브레이크 룬(B)", "PR414", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR414", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
};
}

CatalogView GetRunes() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
