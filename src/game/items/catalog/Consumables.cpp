#include "Consumables.h"
#include <iterator>

namespace Priston::Items
{
namespace
{
const sITEM entries[] = {

// sinPM1


		//Potion
		{ sinPM1 | sin01, "Small  Mana Potion", "PM101", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pm101", 0, SIN_SOUND_POTION },
		{ sinPM1 | sin02, "Middle Mana Potion", "PM102", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pm101", 0, SIN_SOUND_POTION },
		{ sinPM1 | sin03, "High   Mana Potion", "PM103", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pm101", 0, SIN_SOUND_POTION },
		{ sinPM1 | sin04, "Greate Mana Potion", "PM104", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pm101", 0, SIN_SOUND_POTION },
// sinPL1


		{ sinPL1 | sin01, "Small  Life Potion", "PL101", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pl101", 0, SIN_SOUND_POTION },
		{ sinPL1 | sin02, "Middle Life Potion", "PL102", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pl101", 0, SIN_SOUND_POTION },
		{ sinPL1 | sin03, "High   Life Potion", "PL103", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pl101", 0, SIN_SOUND_POTION },
		{ sinPL1 | sin04, "Greate Life Potion", "PL104", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "pl101", 0, SIN_SOUND_POTION },
// sinPS1


		{ sinPS1 | sin01, "Small  Stamina Potion", "PS101", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "ps101", 0, SIN_SOUND_POTION },
		{ sinPS1 | sin02, "Middle Stamina Potion", "PS102", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "ps101", 0, SIN_SOUND_POTION },
		{ sinPS1 | sin03, "High   Stamina Potion", "PS103", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "ps101", 0, SIN_SOUND_POTION },
		{ sinPS1 | sin04, "Greate Stamina Potion", "PS104", ITEMSIZE * 1, ITEMSIZE * 1, "Potion", ITEM_CLASS_POTION, "ps101", 0, SIN_SOUND_POTION },
// sinEC1


		//귀환 아이템 
		{ sinEC1 | sin01, "리카르텐 귀환", "EC101", ITEMSIZE * 2, ITEMSIZE * 1, "Potion", ITEM_CLASS_ECORE, "ec101", 0, SIN_SOUND_Armlet },
		{ sinEC1 | sin02, "네비스코 귀환", "EC102", ITEMSIZE * 2, ITEMSIZE * 1, "Potion", ITEM_CLASS_ECORE, "ec102", 0, SIN_SOUND_Armlet },
		{ sinEC1 | sin03, "루이넨   귀환", "EC103", ITEMSIZE * 2, ITEMSIZE * 1, "Potion", ITEM_CLASS_ECORE, "ec102", 0, SIN_SOUND_Armlet },
		{ sinEC1 | sin04, "필라이   귀환", "EC104", ITEMSIZE * 2, ITEMSIZE * 1, "Potion", ITEM_CLASS_ECORE, "ec102", 0, SIN_SOUND_Armlet },
		{ sinEC1 | sin05, "유니온   코어", "EC105", ITEMSIZE * 2, ITEMSIZE * 1, "Potion", ITEM_CLASS_ECORE, "ec102", 0, SIN_SOUND_Armlet },
// sinFO1


		//Force Orb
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
		// 박재원 - 일반 포스 2종 추가(벨룸, 오르도 포스 추가)
		{ sinFO1 | sin13, "Bellum Force", "FO113", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os113", 0, SIN_SOUND_SHELTOM },
		{ sinFO1 | sin14, "Ordo Force", "FO114", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os114", 0, SIN_SOUND_SHELTOM },

		// 박재원 - 매직 포스 14종 추가(매직 포스 추가)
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

		// 박재원 -빌링 매직 포스 추가
		{ sinFO1 | sin35, "Magic Force(1H)", "FO135", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os135", 0, SIN_SOUND_SHELTOM },
		{ sinFO1 | sin36, "Magic Force(3H)", "FO136", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os136", 0, SIN_SOUND_SHELTOM },
		{ sinFO1 | sin37, "Magic Force(1Day)", "FO137", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_FORCEORB, "os137", 0, SIN_SOUND_SHELTOM },
// sinSE1


		//Seel (아이템 재구성)                                               
		{ sinSE1 | sin01, "제라", "SE101", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SEEL, "SE101", 0, SIN_SOUND_SHELTOM },
		{ sinSE1 | sin02, "니이드", "SE102", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SEEL, "SE102", 0, SIN_SOUND_SHELTOM },
		{ sinSE1 | sin03, "지푸", "SE103", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SEEL, "SE103", 0, SIN_SOUND_SHELTOM },
		// 박재원 - 테이와즈 씰 추가
		{ sinSE1 | sin04, "테이와즈", "SE104", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SEEL, "SE104", 0, SIN_SOUND_SHELTOM },
// sinGP1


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
		///요기에 추가되는 크리스탈을 넣는다 
		{ sinGP1 | sin17, "스켈레톤 크리스탈", "GP117", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
		{ sinGP1 | sin18, "게이아스 크리스탈", "GP118", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
		{ sinGP1 | sin19, "인페르나 크리스탈", "GP119", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
		// pluto 익스트림 크리스탈 마벨 크리스탈 가디안 디바인
		{ sinGP1 | sin20, "익스트림 크리스탈", "GP120", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
		{ sinGP1 | sin21, "마벨 크리스탈", "GP121", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
		{ sinGP1 | sin22, "가디안 디바인", "GP122", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
		{ sinGP1 | sin41, "드래곤 크리스탈", "GP141", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP101", 0, SIN_SOUND_MAGICIAL },
// sinGP2


		// 장별 - 소울스톤
		{ sinGP2 | sin01, "그린 소울스톤", "GP201", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP201", 0, SIN_SOUND_MAGICIAL },
		{ sinGP2 | sin02, "옐로우 소울스톤", "GP202", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP202", 0, SIN_SOUND_MAGICIAL },
		{ sinGP2 | sin03, "블루 소울스톤", "GP203", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP203", 0, SIN_SOUND_MAGICIAL },
		{ sinGP2 | sin04, "마젠타 소울스톤", "GP204", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP204", 0, SIN_SOUND_MAGICIAL },
		{ sinGP2 | sin05, "싸이언 소울스톤", "GP205", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP205", 0, SIN_SOUND_MAGICIAL },
		{ sinGP2 | sin06, "바이올렛 소울스톤", "GP206", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP206", 0, SIN_SOUND_MAGICIAL },
		{ sinGP2 | sin07, "레드 소울스톤", "GP207", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP207", 0, SIN_SOUND_MAGICIAL },
		{ sinGP2 | sin08, "블랙 소울스톤", "GP208", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP208", 0, SIN_SOUND_MAGICIAL },
		{ sinGP2 | sin09, "플래티넘 소울스톤", "GP209", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "GP209", 0, SIN_SOUND_MAGICIAL },

};
}

ItemCategory Consumables() noexcept
{
    return {entries, std::size(entries)};
}
}
