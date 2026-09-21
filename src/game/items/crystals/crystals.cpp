#include "game/items/crystals/crystals.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
    { sinSD2 | sin01, "폭탄", "SD201", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD201", 0, SIN_SOUND_Armlet },
    { sinSD2 | sin02, "시계", "SD202", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD202", 0, SIN_SOUND_Armlet },
    { sinSD2 | sin03, "아이스크림", "SD203", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD203", 0, SIN_SOUND_Armlet },
    { sinSD2 | sin04, "토끼인형", "SD204", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD204", 0, SIN_SOUND_Armlet },
    { sinSD2 | sin05, "달의 수정구", "SD205", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD205", 0, SIN_SOUND_Armlet },
    { sinSD2 | sin06, "태양의 수정구", "SD206", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD206", 0, SIN_SOUND_Armlet },
    { sinSD2 | sin07, "천공의 수정구", "SD207", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD207", 0, SIN_SOUND_Armlet },
    { sinBS1 | sin01, "벨라토스톤(소)", "BS101", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BS101", 0, SIN_SOUND_SHELTOM },
    { sinBS1 | sin02, "벨라토스톤(중)", "BS102", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BS102", 0, SIN_SOUND_SHELTOM },
    { sinBS1 | sin03, "벨라토스톤(대)", "BS103", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BS103", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin01, "아타나시아", "BC101", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC101", 0, SIN_SOUND_Armlet },
    { sinBC1 | sin02, "데들리 에지", "BC102", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC101", 0, SIN_SOUND_Armlet },
    { sinBC1 | sin03, "어베일 오브 이베이드", "BC103", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC101", 0, SIN_SOUND_Armlet },
    { sinBC1 | sin04, "볼스터 리커버리", "BC104", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC101", 0, SIN_SOUND_Armlet },
    { sinBC1 | sin05, "리스토레이션", "BC105", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC101", 0, SIN_SOUND_Armlet },
    { sinBC1 | sin06, "디파이언스 스톤", "BC106", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin07, "디파이언스 스톤", "BC107", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin08, "디파이언스 스톤", "BC108", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin09, "마이트 스톤", "BC109", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin10, "마이트 스톤", "BC110", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin11, "마이트 스톤", "BC111", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin12, "마이트 스톤", "BC112", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin13, "마이트 스톤", "BC113", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin14, "마이트 스톤", "BC114", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin15, "마이트 스톤", "BC115", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin16, "마이트 스톤", "BC116", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin21, "생명력 부스터(1시간)", "BC121", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC121", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin22, "생명력 부스터(3시간)", "BC122", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC122", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin23, "생명력 부스터(1일)", "BC123", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC123", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin24, "기력 부스터(1시간)", "BC124", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC124", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin25, "기력 부스터(3시간)", "BC125", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC125", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin26, "기력 부스터(1일)", "BC126", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC126", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin27, "근력 부스터(1시간)", "BC127", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC127", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin28, "근력 부스터(3시간)", "BC128", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC128", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin29, "근력 부스터(1일)", "BC129", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC129", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin30, "스킬 딜레이(1시간)", "BC130", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC130", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin31, "스킬 딜레이(3시간)", "BC131", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC131", 0, SIN_SOUND_SHELTOM },
    { sinBC1 | sin32, "스킬 딜레이(1일)", "BC132", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC132", 0, SIN_SOUND_SHELTOM },
};
}

CatalogView GetCrystals() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
