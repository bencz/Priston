#include "game/items/events/events.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
    { sinSP1 | sin01, "작은 송편", "SP101", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP101", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin02, "큰   송편", "SP102", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP102", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin03, "삼계탕", "SP103", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP103", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin05, "선물상자1", "SP105", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin06, "선물상자2", "SP106", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin07, "선물상자3", "SP107", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin08, "선물상자4", "SP108", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin09, "선물상자5", "SP109", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin10, "선물상자6", "SP110", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin15, "수박", "SP115", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP115", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin26, "별", "SP126", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP126", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin27, "P", "SP127", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP127", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin28, "R", "SP128", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP128", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin29, "I", "SP129", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP129", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin30, "S", "SP130", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP130", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin31, "T", "SP131", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP131", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin32, "O", "SP132", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP132", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin33, "N", "SP133", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP133", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin34, "호랑이 캡슐", "SP134", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP134", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin35, "초콜릿", "SP135", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP135", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin36, "캔디", "SP136", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP136", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin37, "비취", "SP137", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP137", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin38, "에메랄드", "SP138", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP138", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin39, "카라의 눈물", "SP139", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP139", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin40, "축구공 포션", "SP140", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP140", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin42, "수박", "SP142", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP142", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin60, "영", "SP160", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP160", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin61, "화", "SP161", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP161", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin62, "혈", "SP162", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP162", 0, SIN_SOUND_Armlet },
    { sinSP1 | sin63, "투", "SP163", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP163", 0, SIN_SOUND_Armlet },
    { sinGP1 | sin01, "호피	  ", "GP101", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
    { sinGP1 | sin02, "홉고블린 ", "GP102", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
    { sinGP1 | sin03, "디코이   ", "GP103", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
    { sinGP1 | sin04, "바곤     ", "GP104", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
    { sinGP1 | sin05, "헤드커터 ", "GP105", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
    { sinGP1 | sin06, "파이곤   ", "GP106", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
    { sinGP1 | sin07, "킹호피   ", "GP107", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
    { sinGP1 | sin08, "헐크     ", "GP108", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
    { sinGP1 | sin09, "랜덤     ", "GP109", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL }, //랜덤 크리스탈
    { sinGP1 | sin10, "클랜     ", "GP110", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL }, //클랜 크리스탈
    { sinGP1 | sin11, "웹       ", "GP111", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL }, //클랜 크리스탈
    { sinGP1 | sin12, "다크스팩터", "GP112", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL }, //클랜 크리스탈
    { sinGP1 | sin13, "아이언가드", "GP113", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL }, //클랜 크리스탈
    { sinGP1 | sin14, "리카르덴 민병대", "GP114", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL }, //클랜 크리스탈
    { sinGP1 | sin15, "리카르덴 경비대", "GP115", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL }, //클랜 크리스탈
    { sinGP1 | sin16, "블레스왕국 수비대", "GP116", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL }, //클랜 크리스탈
    { sinGP1 | sin17, "스켈레톤 크리스탈", "GP117", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
    { sinGP1 | sin18, "게이아스 크리스탈", "GP118", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
    { sinGP1 | sin19, "인페르나 크리스탈", "GP119", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
    { sinGP1 | sin20, "익스트림 크리스탈", "GP120", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
    { sinGP1 | sin21, "마벨 크리스탈", "GP121", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
    { sinGP1 | sin22, "가디안 디바인", "GP122", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
    { sinGP2 | sin01, "그린 소울스톤", "GP201", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP201", 0, SIN_SOUND_MAGICIAL },
    { sinGP2 | sin02, "옐로우 소울스톤", "GP202", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP202", 0, SIN_SOUND_MAGICIAL },
    { sinGP2 | sin03, "블루 소울스톤", "GP203", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP203", 0, SIN_SOUND_MAGICIAL },
    { sinGP2 | sin04, "마젠타 소울스톤", "GP204", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP204", 0, SIN_SOUND_MAGICIAL },
    { sinGP2 | sin05, "싸이언 소울스톤", "GP205", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP205", 0, SIN_SOUND_MAGICIAL },
    { sinGP2 | sin06, "바이올렛 소울스톤", "GP206", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP206", 0, SIN_SOUND_MAGICIAL },
    { sinGP2 | sin07, "레드 소울스톤", "GP207", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP207", 0, SIN_SOUND_MAGICIAL },
    { sinGP2 | sin08, "블랙 소울스톤", "GP208", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP208", 0, SIN_SOUND_MAGICIAL },
    { sinGP2 | sin09, "플래티넘 소울스톤", "GP209", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP209", 0, SIN_SOUND_MAGICIAL },
    { sinGF1 | sin01, "별상품권", "GF101", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF101", 0, SIN_SOUND_Armlet },
    { sinGF1 | sin03, "구미호목걸이1", "GF103", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF103", 0, SIN_SOUND_Armlet },
    { sinGF1 | sin04, "구미호목걸이2", "GF104", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF104", 0, SIN_SOUND_Armlet },
    { sinGF1 | sin05, "빛나는 가루", "GF105", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_QUEST, "GF105", 0, SIN_SOUND_Armlet },
    { sinGF1 | sin06, "반짝   가루", "GF106", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_QUEST, "GF106", 0, SIN_SOUND_Armlet },
    { sinGF1 | sin07, "나인아뮬렛", "GF107", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF107", 0, SIN_SOUND_Armlet },
    { sinGF1 | sin08, "테일아뮬렛", "GF108", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF108", 0, SIN_SOUND_Armlet },
    { sinGF1 | sin02, "역겨운 진액", "GF102", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_QUEST, "GF102", 0, SIN_SOUND_POTION },
    { sinPZ1 | sin00, "복주머니", "PZ100", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ100", 0, SIN_SOUND_Armlet },
    { sinPZ1 | sin01, "퍼즐1", "PZ101", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ1 | sin02, "퍼즐2", "PZ102", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ1 | sin03, "퍼즐3", "PZ103", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ1 | sin04, "퍼즐4", "PZ104", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ1 | sin05, "퍼즐5", "PZ105", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ1 | sin06, "퍼즐6", "PZ106", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ1 | sin07, "퍼즐7", "PZ107", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ1 | sin08, "퍼즐8", "PZ108", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ2 | sin01, "퍼즐1", "PZ201", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ2 | sin02, "퍼즐2", "PZ202", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ2 | sin03, "퍼즐3", "PZ203", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ2 | sin04, "퍼즐4", "PZ204", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ2 | sin05, "퍼즐5", "PZ205", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ2 | sin06, "퍼즐6", "PZ206", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ2 | sin07, "퍼즐7", "PZ207", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinPZ2 | sin08, "퍼즐8", "PZ208", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
    { sinCH1 | sin01, "초콜렛1", "CH101", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "CH101", 0, SIN_SOUND_Armlet },
    { sinCH1 | sin02, "초콜렛2", "CH102", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "CH102", 0, SIN_SOUND_Armlet },
    { sinCH1 | sin03, "사탕1", "CH103", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "CH103", 0, SIN_SOUND_Armlet },
    { sinCH1 | sin04, "사탕2", "CH104", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "CH104", 0, SIN_SOUND_Armlet },
};
}

CatalogView GetEvents() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
