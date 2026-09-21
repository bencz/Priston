#include "game/items/quests/quests.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
    { sinQT1 | sin01, "전업아이템", "QT101", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT101", 0, SIN_SOUND_Armlet },
    { sinQT1 | sin02, "전업아이템", "QT102", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT102", 0, SIN_SOUND_Armlet },
    { sinQT1 | sin03, "전업아이템", "QT103", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT103", 0, SIN_SOUND_Armlet },
    { sinQT1 | sin04, "로얄제리", "QT104", ITEMSIZE * 2, ITEMSIZE * 2, "Make", ITEM_CLASS_QUEST, "QT104", 0, SIN_SOUND_MAGICIAL },
    { sinQT1 | sin05, "발모제", "QT105", ITEMSIZE * 2, ITEMSIZE * 2, "Make", ITEM_CLASS_QUEST, "QT105", 0, SIN_SOUND_MAGICIAL },
    { sinQT1 | sin06, "뱀프쉘텀  ", "QT106", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT106", 0, SIN_SOUND_SHELTOM },
    { sinQT1 | sin07, "로이트라", "QT107", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT107", 0, SIN_SOUND_MAGICIAL },
    { sinQT1 | sin08, "칼리아의눈물", "QT108", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT108", 0, SIN_SOUND_MAGICIAL },
    { sinQT1 | sin09, "골덴 뱀프", "QT109", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT109", 0, SIN_SOUND_SHELTOM },
    { sinQT1 | sin10, "실버 뱀프", "QT110", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT110", 0, SIN_SOUND_SHELTOM },
    { sinQT1 | sin11, "브론즈 뱀프", "QT111", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT111", 0, SIN_SOUND_SHELTOM },
    { sinQT1 | sin12, "추천서", "QT112", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT112", 0, SIN_SOUND_Armlet },
    { sinQT1 | sin13, "로열아뮬렛", "QT113", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT113", 0, SIN_SOUND_RING },
    { sinQT1 | sin14, "막대사탕", "QT114", ITEMSIZE * 1, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT114", 0, SIN_SOUND_SHELTOM },
    { sinQT1 | sin15, "생크림 케익", "QT115", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT115", 0, SIN_SOUND_Armlet },
    { sinQT1 | sin16, "엄프의 망치", "QT116", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT116", 0, SIN_SOUND_RING },
    { sinQW1 | sin01, "윙1	          ", "QW101", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW101", 0, SIN_SOUND_MAGICIAL }, //메탈
    { sinQW1 | sin02, "윙2		      ", "QW102", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW102", 0, SIN_SOUND_MAGICIAL }, //실버
    { sinQW1 | sin03, "윙3			  ", "QW103", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW103", 0, SIN_SOUND_MAGICIAL }, //골드
    { sinQW1 | sin04, "윙4			  ", "QW104", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW104", 0, SIN_SOUND_MAGICIAL }, //다이아
    { sinQW1 | sin05, "윙5			  ", "QW105", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW105", 0, SIN_SOUND_MAGICIAL }, //케이아스
    { sinQW1 | sin06, "윙6			  ", "QW106", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW106", 0, SIN_SOUND_MAGICIAL }, //익스트림윙
};
}

CatalogView GetQuests() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
