#include "SpecialItems.h"
#include <iterator>

namespace Priston::Items
{
namespace
{
const sITEM entries[] = {

// sinBS1


		{ sinBS1 | sin01, "벨라토스톤(소)", "BS101", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BS101", 0, SIN_SOUND_SHELTOM },
		{ sinBS1 | sin02, "벨라토스톤(중)", "BS102", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BS102", 0, SIN_SOUND_SHELTOM },
		{ sinBS1 | sin03, "벨라토스톤(대)", "BS103", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BS103", 0, SIN_SOUND_SHELTOM },
// sinPR1


		{ sinPR1 | sin01, "보라빛 광석", "PR101", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR101", 0, SIN_SOUND_SHELTOM },
		{ sinPR1 | sin02, "은빛 광석", "PR102", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR102", 0, SIN_SOUND_SHELTOM },
		{ sinPR1 | sin03, "금빛 광석", "PR103", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR103", 0, SIN_SOUND_SHELTOM },
		{ sinPR1 | sin04, "하늘빛 광석", "PR104", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR104", 0, SIN_SOUND_SHELTOM },
		{ sinPR1 | sin05, "남빛 광석", "PR105", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR105", 0, SIN_SOUND_SHELTOM },
		{ sinPR1 | sin06, "주황빛 광석", "PR106", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR106", 0, SIN_SOUND_SHELTOM },
		{ sinPR1 | sin07, "붉은빛 광석", "PR107", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR107", 0, SIN_SOUND_SHELTOM },
		{ sinPR1 | sin08, "초록빛 광석", "PR108", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR108", 0, SIN_SOUND_SHELTOM },
// sinPR2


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
// sinPR3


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
// sinPR4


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
// sinQT1


		//퀘스트 아이템
		{ sinQT1 | sin01, "전업아이템", "QT101", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT101", 0, SIN_SOUND_Armlet },
		{ sinQT1 | sin02, "전업아이템", "QT102", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT102", 0, SIN_SOUND_Armlet },
		{ sinQT1 | sin03, "전업아이템", "QT103", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT103", 0, SIN_SOUND_Armlet },

		//MakeResultItem
		{ sinQT1 | sin04, "로얄제리", "QT104", ITEMSIZE * 2, ITEMSIZE * 2, "Make", ITEM_CLASS_QUEST, "QT104", 0, SIN_SOUND_MAGICIAL },
		{ sinQT1 | sin05, "발모제", "QT105", ITEMSIZE * 2, ITEMSIZE * 2, "Make", ITEM_CLASS_QUEST, "QT105", 0, SIN_SOUND_MAGICIAL },
		{ sinQT1 | sin06, "뱀프쉘텀  ", "QT106", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT106", 0, SIN_SOUND_SHELTOM },

		//LevelQuest
		{ sinQT1 | sin07, "로이트라", "QT107", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT107", 0, SIN_SOUND_MAGICIAL },
		{ sinQT1 | sin08, "칼리아의눈물", "QT108", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT108", 0, SIN_SOUND_MAGICIAL },
		{ sinQT1 | sin09, "골덴 뱀프", "QT109", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT109", 0, SIN_SOUND_SHELTOM },
		{ sinQT1 | sin10, "실버 뱀프", "QT110", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT110", 0, SIN_SOUND_SHELTOM },
		{ sinQT1 | sin11, "브론즈 뱀프", "QT111", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT111", 0, SIN_SOUND_SHELTOM },
		{ sinQT1 | sin12, "추천서", "QT112", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT112", 0, SIN_SOUND_Armlet },
		{ sinQT1 | sin13, "로열아뮬렛", "QT113", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT113", 0, SIN_SOUND_RING },

		//초보 퀘스트
		{ sinQT1 | sin14, "막대사탕", "QT114", ITEMSIZE * 1, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT114", 0, SIN_SOUND_SHELTOM },
		{ sinQT1 | sin15, "생크림 케익", "QT115", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT115", 0, SIN_SOUND_Armlet },
		{ sinQT1 | sin16, "엄프의 망치", "QT116", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT116", 0, SIN_SOUND_RING },

		// Tier-5 job change quest
		{ sinQT1 | sin25, "문스톤", "QT125", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT125", 0, SIN_SOUND_RING },
		{ sinQT1 | sin26, "헤스티안의 보석", "QT126", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT126", 0, SIN_SOUND_RING },
		{ sinQT1 | sin27, "저주받은 반지", "QT127", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT127", 0, SIN_SOUND_RING },
		{ sinQT1 | sin28, "응집된 마력 결정체", "QT128", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT128", 0, SIN_SOUND_RING },
		{ sinQT1 | sin29, "정화된 약혼반지", "QT129", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT129", 0, SIN_SOUND_RING },
		{ sinQT1 | sin30, "수상한 문서", "QT130", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT130", 0, SIN_SOUND_RING },
		{ sinQT1 | sin31, "샬론의 보고서", "QT131", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT131", 0, SIN_SOUND_RING },
		{ sinQT1 | sin32, "불안정한 마력 수정", "QT132", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT132", 0, SIN_SOUND_RING },
		{ sinQT1 | sin33, "소멸 폭탄", "QT133", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT133", 0, SIN_SOUND_RING },
		{ sinQT1 | sin36, "영혼 응집체", "QT136", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT136", 0, SIN_SOUND_RING },
		{ sinQT1 | sin37, "악마의 영혼 결정", "QT137", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT137", 0, SIN_SOUND_RING },
		{ sinQT1 | sin38, "악마의 영혼 결정", "QT138", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT138", 0, SIN_SOUND_RING },
		{ sinQT1 | sin39, "악마의 영혼 결정", "QT139", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT139", 0, SIN_SOUND_RING },
		{ sinQT1 | sin40, "악마의 영혼 결정", "QT140", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT140", 0, SIN_SOUND_RING },
		{ sinQT1 | sin41, "악마의 영혼 응집체", "QT141", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT141", 0, SIN_SOUND_RING },
		{ sinQT1 | sin42, "마력 감옥", "QT142", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT142", 0, SIN_SOUND_RING },
		{ sinQT1 | sin43, "일급 비밀 문서", "QT143", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT143", 0, SIN_SOUND_RING },
// sinSP1



		//이벤트 아이템 (송편)
		{ sinSP1 | sin01, "작은 송편", "SP101", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP101", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin02, "큰   송편", "SP102", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP102", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin03, "삼계탕", "SP103", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP103", 0, SIN_SOUND_Armlet },
		// pluto 선물상자
		{ sinSP1 | sin05, "선물상자1", "SP105", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin06, "선물상자2", "SP106", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin07, "선물상자3", "SP107", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin08, "선물상자4", "SP108", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin09, "선물상자5", "SP109", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin10, "선물상자6", "SP110", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
		// 수박 아이템 추가	
		{ sinSP1 | sin15, "수박", "SP115", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP115", 0, SIN_SOUND_Armlet },
		//		{sinSP1|sin16  ,"커플링"			,"SP116",  ITEMSIZE*1, ITEMSIZE*1,"Event",ITEM_CLASS_ECORE,"SP116" ,0,SIN_SOUND_Armlet},

		// 박재원 - 밤하늘의 소원이벤트
		{ sinSP1 | sin26, "별", "SP126", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP126", 0, SIN_SOUND_Armlet },

		// 박재원 - 알파벳 조합 이벤트
		{ sinSP1 | sin27, "P", "SP127", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP127", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin28, "R", "SP128", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP128", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin29, "I", "SP129", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP129", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin30, "S", "SP130", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP130", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin31, "T", "SP131", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP131", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin32, "O", "SP132", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP132", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin33, "N", "SP133", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP133", 0, SIN_SOUND_Armlet },

		// 박재원 - 호랑이 캡슐 추가
		{ sinSP1 | sin34, "호랑이 캡슐", "SP134", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP134", 0, SIN_SOUND_Armlet },

		{ sinSP1 | sin35, "초콜릿", "SP135", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP135", 0, SIN_SOUND_Armlet },
		// 장별 - 캔디데이즈
		{ sinSP1 | sin36, "캔디", "SP136", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP136", 0, SIN_SOUND_Armlet },
		// 장별 - 매지컬그린
		{ sinSP1 | sin37, "비취", "SP137", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP137", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin38, "에메랄드", "SP138", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP138", 0, SIN_SOUND_Armlet },

		// 장별 - 카라의 눈물
		{ sinSP1 | sin39, "카라의 눈물", "SP139", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP139", 0, SIN_SOUND_Armlet },

		// 박재원 - 2010 월드컵 이벤트(축구공 포션)
		{ sinSP1 | sin40, "축구공 포션", "SP140", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP140", 0, SIN_SOUND_Armlet },

		// 장별 - 수박 아이템
		{ sinSP1 | sin42, "수박", "SP142", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP142", 0, SIN_SOUND_Armlet },

		// 장별 - 영화 혈투
		{ sinSP1 | sin60, "영", "SP160", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP160", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin61, "화", "SP161", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP161", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin62, "혈", "SP162", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP162", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin63, "투", "SP163", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP163", 0, SIN_SOUND_Armlet },
// sinQW1



		{ sinQW1 | sin01, "윙1	          ", "QW101", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW101", 0, SIN_SOUND_MAGICIAL }, //메탈
		{ sinQW1 | sin02, "윙2		      ", "QW102", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW102", 0, SIN_SOUND_MAGICIAL }, //실버
		{ sinQW1 | sin03, "윙3			  ", "QW103", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW103", 0, SIN_SOUND_MAGICIAL }, //골드
		{ sinQW1 | sin04, "윙4			  ", "QW104", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW104", 0, SIN_SOUND_MAGICIAL }, //다이아
		{ sinQW1 | sin05, "윙5			  ", "QW105", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW105", 0, SIN_SOUND_MAGICIAL }, //케이아스
		//로스트 아일랜드 성근 추가 
		{ sinQW1 | sin06, "윙6			  ", "QW106", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW106", 0, SIN_SOUND_MAGICIAL }, //익스트림윙
// sinGF1


		{ sinGF1 | sin01, "별상품권", "GF101", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF101", 0, SIN_SOUND_Armlet },
		//{sinGF1|sin02 ,"바벨상품권"			,"GF102",ITEMSIZE*2,ITEMSIZE*2,"Event",ITEM_CLASS_QUEST,"GF102",0,SIN_SOUND_Armlet},
		{ sinGF1 | sin03, "구미호목걸이1", "GF103", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF103", 0, SIN_SOUND_Armlet },
		{ sinGF1 | sin04, "구미호목걸이2", "GF104", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF104", 0, SIN_SOUND_Armlet },
		//반짝반짝 빛나는 가루 //크리스마스
		{ sinGF1 | sin05, "빛나는 가루", "GF105", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_QUEST, "GF105", 0, SIN_SOUND_Armlet },
		{ sinGF1 | sin06, "반짝   가루", "GF106", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_QUEST, "GF106", 0, SIN_SOUND_Armlet },

		// 장별 - 조사원을 찾아라
		{ sinGF1 | sin07, "나인아뮬렛", "GF107", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF107", 0, SIN_SOUND_Armlet },
		{ sinGF1 | sin08, "테일아뮬렛", "GF108", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF108", 0, SIN_SOUND_Armlet },

		//역겨운 진액 
		{ sinGF1 | sin02, "역겨운 진액", "GF102", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_QUEST, "GF102", 0, SIN_SOUND_POTION },
// sinPZ1



		//아이템 퍼즐 맞추기 이벤트  (끝날때꺼정 복주머니 인덱스 움지이면안됨)
		{ sinPZ1 | sin00, "복주머니", "PZ100", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ100", 0, SIN_SOUND_Armlet },


		//무기류 퍼즐
		{ sinPZ1 | sin01, "퍼즐1", "PZ101", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ1 | sin02, "퍼즐2", "PZ102", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ1 | sin03, "퍼즐3", "PZ103", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ1 | sin04, "퍼즐4", "PZ104", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ1 | sin05, "퍼즐5", "PZ105", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ1 | sin06, "퍼즐6", "PZ106", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ1 | sin07, "퍼즐7", "PZ107", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ1 | sin08, "퍼즐8", "PZ108", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
// sinPZ2


		//방어구 퍼즐
		{ sinPZ2 | sin01, "퍼즐1", "PZ201", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ2 | sin02, "퍼즐2", "PZ202", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ2 | sin03, "퍼즐3", "PZ203", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ2 | sin04, "퍼즐4", "PZ204", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ2 | sin05, "퍼즐5", "PZ205", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ2 | sin06, "퍼즐6", "PZ206", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ2 | sin07, "퍼즐7", "PZ207", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ2 | sin08, "퍼즐8", "PZ208", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
// sinCH1


		//발렌타인데이 초콜릿 & 화이트데이 사탕
		{ sinCH1 | sin01, "초콜렛1", "CH101", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "CH101", 0, SIN_SOUND_Armlet },
		{ sinCH1 | sin02, "초콜렛2", "CH102", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "CH102", 0, SIN_SOUND_Armlet },
		{ sinCH1 | sin03, "사탕1", "CH103", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "CH103", 0, SIN_SOUND_Armlet },
		{ sinCH1 | sin04, "사탕2", "CH104", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "CH104", 0, SIN_SOUND_Armlet },
// sinSD2


		//Sod2 발생아이템  (인벤토리로 들어오지않고 실시간으로 사용된다)
		{ sinSD2 | sin01, "폭탄", "SD201", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD201", 0, SIN_SOUND_Armlet },
		{ sinSD2 | sin02, "시계", "SD202", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD202", 0, SIN_SOUND_Armlet },
		{ sinSD2 | sin03, "아이스크림", "SD203", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD203", 0, SIN_SOUND_Armlet },
		{ sinSD2 | sin04, "토끼인형", "SD204", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD204", 0, SIN_SOUND_Armlet },
		{ sinSD2 | sin05, "달의 수정구", "SD205", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD205", 0, SIN_SOUND_Armlet },
		{ sinSD2 | sin06, "태양의 수정구", "SD206", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD206", 0, SIN_SOUND_Armlet },
		{ sinSD2 | sin07, "천공의 수정구", "SD207", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD207", 0, SIN_SOUND_Armlet },
// sinBC1


		//공성전 발생 아이템(스크롤)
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

		// 박재원 - 부스터 아이템(생명력, 기력, 근력)
		{ sinBC1 | sin21, "생명력 부스터(1시간)", "BC121", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC121", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin22, "생명력 부스터(3시간)", "BC122", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC122", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin23, "생명력 부스터(1일)", "BC123", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC123", 0, SIN_SOUND_SHELTOM },

		{ sinBC1 | sin24, "기력 부스터(1시간)", "BC124", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC124", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin25, "기력 부스터(3시간)", "BC125", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC125", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin26, "기력 부스터(1일)", "BC126", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC126", 0, SIN_SOUND_SHELTOM },

		{ sinBC1 | sin27, "근력 부스터(1시간)", "BC127", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC127", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin28, "근력 부스터(3시간)", "BC128", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC128", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin29, "근력 부스터(1일)", "BC129", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC129", 0, SIN_SOUND_SHELTOM },

		// 장별 - 스킬 딜레이
		{ sinBC1 | sin30, "스킬 딜레이(1시간)", "BC130", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC130", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin31, "스킬 딜레이(3시간)", "BC131", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC131", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin32, "스킬 딜레이(1일)", "BC132", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC132", 0, SIN_SOUND_SHELTOM },
// sinBI1


		//프리미엄 부분 유료화 아이템========================================================================================== 
		{ sinBI1 | sin01, "블루 스톤", "BI101", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI101", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin02, "레드 스톤", "BI102", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI102", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin03, "그린 스톤", "BI103", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI103", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin04, "부활주문서", "BI104", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI104", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin05, "이터널 라이프", "BI105", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI105", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin06, "페이틀 에지", "BI106", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI106", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin07, "어버트 스크롤", "BI107", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI107", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin08, "텔레포트 코어", "BI108", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI108", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin09, "얼큰이 물약", "BI109", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI109", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin10, "에이징 스톤", "BI110", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI110", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin11, "코퍼 오어", "BI111", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI111", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin12, "써드 아이즈(1일)", "BI112", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI112", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin13, "경험치증가 포션(1일)", "BI113", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI113", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin14, "써드 아이즈(7일)", "BI114", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI114", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin15, "경험치증가 포션(7일)", "BI115", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI115", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin16, "헤어틴트 포션(A형)", "BI116", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI116", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin17, "헤어틴트 포션(B형)", "BI117", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI117", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin18, "헤어틴트 포션(C형)", "BI118", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI118", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin19, "뱀피릭 커스핏(15분)", "BI119", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI119", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin20, "뱀피릭 커스핏(30분)", "BI120", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI120", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin21, "마나 리차징 포션(15분)", "BI121", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI121", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin22, "마나 리차징 포션(30분)", "BI122", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI122", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin23, "폭 죽", "BI123", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI123", 0, SIN_SOUND_POTION },

		//==================== 베트남요청  경험치포션 ( 50 % ) ============= 성근 =================================================

		{ sinBI1 | sin24, /* 경험치증가 포션(50% 1일) */ "\xB0\xE6\xC7\xE8\xC4\xA1\xC1\xF5\xB0\xA1\x20\xC6\xF7\xBC\xC7\x28\x35\x30\x25\x20\x31\xC0\xCF\x29", "BI124", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI124", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin25, /* 경험치증가 포션(50% 7일) */ "\xB0\xE6\xC7\xE8\xC4\xA1\xC1\xF5\xB0\xA1\x20\xC6\xF7\xBC\xC7\x28\x35\x30\x25\x20\x37\xC0\xCF\x29", "BI125", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI125", 0, SIN_SOUND_POTION },

		// pluto 추가 캐쉬 아이템
		{ sinBI1 | sin26, "마이트 오브 아웰(7일)", "BI126", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI126", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin27, "마이트 오브 아웰(30일)", "BI127", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI127", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin28, "마나 리듀스 포션(1일)", "BI128", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI128", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin29, "마나 리듀스 포션(7일)", "BI129", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI129", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin30, "마이트 오브 아웰2(7일)", "BI130", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI130", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin31, "마이트 오브 아웰2(30일)", "BI131", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI131", 0, SIN_SOUND_POTION },
		// pluto 펫(해외)
		{ sinBI1 | sin32, "피닉스펫(1일)", "BI132", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI132", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin33, "피닉스펫(7일)", "BI133", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI132", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin34, "피닉스펫(3시간)", "BI134", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI132", 0, SIN_SOUND_POTION },

		//		{sinBI1|sin35 ,"수표(10000)"         ,"BI135",ITEMSIZE*2,ITEMSIZE*1,"Premium",ITEM_CLASS_ECORE,"BI135",0,SIN_SOUND_COIN},
		//		{sinBI1|sin36 ,"수표(100000)"        ,"BI136",ITEMSIZE*2,ITEMSIZE*1,"Premium",ITEM_CLASS_ECORE,"BI135",0,SIN_SOUND_COIN},
		//		{sinBI1|sin37 ,"수표(500000)"        ,"BI137",ITEMSIZE*2,ITEMSIZE*1,"Premium",ITEM_CLASS_ECORE,"BI135",0,SIN_SOUND_COIN},
		//		{sinBI1|sin38 ,"수표(1000000)"       ,"BI138",ITEMSIZE*2,ITEMSIZE*1,"Premium",ITEM_CLASS_ECORE,"BI135",0,SIN_SOUND_COIN},

		// 박재원 - 에이징 마스터 아이템 추가
		{ sinBI1 | sin36, "에이징 마스터(A)", "BI136", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI136", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin37, "에이징 마스터(B)", "BI137", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI137", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin38, "에이징 마스터(C)", "BI138", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI138", 0, SIN_SOUND_POTION },
		// 박재원 - 스킬 마스터 아이템 추가
		{ sinBI1 | sin39, "스킬 마스터(1차)", "BI139", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI139", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin40, "스킬 마스터(2차)", "BI140", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI140", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin41, "스킬 마스터(3차)", "BI141", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI141", 0, SIN_SOUND_POTION },
		// 박재원 - 이동 상점 아이템
		{ sinBI1 | sin42, "이동 상점", "BI142", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI142", 0, SIN_SOUND_POTION },
		// 박재원 - 경험치증가 포션(100% 1일, 7일 추가)
		{ sinBI1 | sin43, /* 경험치증가 포션(100% 1일) */ "\xB0\xE6\xC7\xE8\xC4\xA1\xC1\xF5\xB0\xA1\x20\xC6\xF7\xBC\xC7\x28\x31\x30\x30\x25\x20\x31\xC0\xCF\x29", "BI143", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI143", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin44, /* 경험치증가 포션(100% 7일) */ "\xB0\xE6\xC7\xE8\xC4\xA1\xC1\xF5\xB0\xA1\x20\xC6\xF7\xBC\xC7\x28\x31\x30\x30\x25\x20\x37\xC0\xCF\x29", "BI144", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI144", 0, SIN_SOUND_POTION },
		// 박재원 - 캐릭터 속성별 스탯 초기화 아이템(5종 - 힘, 정신력, 재능, 민첩성, 건강)
		{ sinBI1 | sin45, "힘 스톤", "BI145", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI145", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin46, "정신 스톤", "BI146", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI146", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin47, "재능 스톤", "BI147", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI147", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin48, "민첩성 스톤", "BI148", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI148", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin49, "건강 스톤", "BI149", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI149", 0, SIN_SOUND_SHELTOM },
		// 박재원 - 경험치증가 포션(100% 1일, 30일 추가)
		{ sinBI1 | sin50, /* 경험치증가 포션(100% 30일) */ "\xB0\xE6\xC7\xE8\xC4\xA1\xC1\xF5\xB0\xA1\x20\xC6\xF7\xBC\xC7\x28\x31\x30\x30\x25\x20\x33\x30\xC0\xCF\x29", "BI150", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI150", 0, SIN_SOUND_POTION },
		// 박재원 - 픽닉스 펫(30일) 추가
		{ sinBI1 | sin51, "피닉스펫(30일)", "BI151", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI151", 0, SIN_SOUND_POTION },
		// 박재원 - 빌링 도우미 펫 추가
		{ sinBI1 | sin52, "테리(30일)", "BI152", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI152", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin53, "넵시스(30일)", "BI153", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI153", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin54, "이오(30일)", "BI154", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI154", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin55, "무트(30일)", "BI155", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI155", 0, SIN_SOUND_POTION },

		// 박재원 - 엘더 코퍼 오어, 슈퍼 에이징 스톤 추가
		{ sinBI1 | sin60, "엘더 코퍼 오어", "BI160", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI160", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin61, "슈퍼 에이징 스톤", "BI161", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI161", 0, SIN_SOUND_SHELTOM },

		// 박재원 - 에이징 마스터(2차) 아이템 추가
		{ sinBI1 | sin62, "에이징 마스터(D)", "BI162", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI162", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin63, "에이징 마스터(E)", "BI163", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI163", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin64, "에이징 마스터(F)", "BI164", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI164", 0, SIN_SOUND_POTION },

		// 장별 - 빌링 도우미 펫 추가(7일)
		{ sinBI1 | sin65, "테리(7일)", "BI165", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI165", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin66, "넵시스(7일)", "BI166", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI166", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin67, "이오(7일)", "BI167", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI167", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin68, "무트(7일)", "BI168", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI168", 0, SIN_SOUND_POTION },


		// 장별 - 빌링 도우미 펫 추가
		{ sinBI1 | sin69, "테리(1일)", "BI169", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI169", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin70, "넵시스(1일)", "BI170", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI170", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin71, "이오(1일)", "BI171", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI171", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin72, "무트(1일)", "BI172", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI172", 0, SIN_SOUND_POTION },

		{ sinBI1 | sin73, "테리(1시간)", "BI173", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI173", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin74, "넵시스(1시간)", "BI174", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI174", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin75, "이오(1시간)", "BI175", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI175", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin76, "무트(1시간)", "BI176", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI176", 0, SIN_SOUND_POTION },

		// 장별 - 피닉스펫(1시간)
		{ sinBI1 | sin77, "피닉스펫(1시간)", "BI177", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI177", 0, SIN_SOUND_POTION },

		// 장별 - 써드 아이즈
		{ sinBI1 | sin78, "써드 아이즈(1시간)", "BI178", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI178", 0, SIN_SOUND_SHELTOM },

		// 장별 - 경험치증가포션(1시간)
		{ sinBI1 | sin79, "경험치증가 포션(1시간)", "BI179", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI179", 0, SIN_SOUND_POTION },

		// 장별 - 경험치증가 포션(100% 1시간)
		{ sinBI1 | sin80, /* 경험치 2배 증가약(1시간) */ "\xB0\xE6\xC7\xE8\xC4\xA1\x20\x32\xB9\xE8\x20\xC1\xF5\xB0\xA1\xBE\xE0\x28\x31\xBD\xC3\xB0\xA3\x29", "BI180", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI180", 0, SIN_SOUND_POTION },

		// 장별 - 뱀피릭 커스핏(1시간)
		{ sinBI1 | sin81, "뱀피릭 커스핏(1시간)", "BI181", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI181", 0, SIN_SOUND_POTION },

		// 장별 - 마나 리차징 포션(1시간)
		{ sinBI1 | sin82, /* 마나 리차징 포션(1시간) */ "\xB8\xB6\xB3\xAA\x20\xB8\xAE\xC2\xF7\xC2\xA1\x20\xC6\xF7\xBC\xC7\x28\x31\xBD\xC3\xB0\xA3\x29", "BI182", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI182", 0, SIN_SOUND_POTION },

		// 장별 - 마나 리듀스(1시간)
		{ sinBI1 | sin83, /* 마나 리듀스 포션(1시간) */ "\xB8\xB6\xB3\xAA\x20\xB8\xAE\xB5\xE0\xBD\xBA\x20\xC6\xF7\xBC\xC7\x28\x31\xBD\xC3\xB0\xA3\x29", "BI183", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI183", 0, SIN_SOUND_POTION },

		// 장별 - 그라비티 스크롤
		{ sinBI1 | sin84, "그라비티 스톤", "BI184", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI184", 0, SIN_SOUND_POTION },

		// 장별 - 슈퍼 에이징 스톤 1.5
		{ sinBI1 | sin85, "슈페리어 코퍼오어", "BI185", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI185", 0, SIN_SOUND_SHELTOM },

		// 장별 - 뱀피릭 커스핏 EX
		{ sinBI1 | sin86, /* 슈퍼 뱀피릭 커스핏(1시간) */ "\xBD\xB4\xC6\xDB\x20\xB9\xEC\xC7\xC7\xB8\xAF\x20\xC4\xBF\xBD\xBA\xC7\xCD\x28\x31\xBD\xC3\xB0\xA3\x29", "BI186", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI186", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin87, /* 슈퍼 뱀피릭 커스핏(3시간) */ "\xBD\xB4\xC6\xDB\x20\xB9\xEC\xC7\xC7\xB8\xAF\x20\xC4\xBF\xBD\xBA\xC7\xCD\x28\x33\xBD\xC3\xB0\xA3\x29", "BI187", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI187", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin88, /* 슈퍼 뱀피릭 커스핏(1일) */ "\xBD\xB4\xC6\xDB\x20\xB9\xEC\xC7\xC7\xB8\xAF\x20\xC4\xBF\xBD\xBA\xC7\xCD\x28\x31\xC0\xCF\x29", "BI188", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI188", 0, SIN_SOUND_POTION },

		// 석지용 - 믹스쳐 리셋 스톤
		{ sinBI1 | sin89, "믹스쳐 리셋 스톤", "BI189", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI189", 0, SIN_SOUND_SHELTOM },

		// 박재원 - 리스펙 스톤
		{ sinBI1 | sin90, "리스펙 스톤", "BI190", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI190", 0, SIN_SOUND_POTION },

		// 박재원 - 근력 리듀스 폰션(1일, 7일)
		{ sinBI1 | sin91, "근력 리듀스 포션(1일)", "BI191", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI191", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin92, "근력 리듀스 포션(7일)", "BI192", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI192", 0, SIN_SOUND_POTION },

		// 석지용 - 필드 코어
		{ sinBI1 | sin93, "필드 코어(1일)", "BI193", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI193", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin94, "필드 코어(7일)", "BI194", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI194", 0, SIN_SOUND_SHELTOM },
// sinBI2



		//========= 패키지 캐쉬 아이템============성근추가060515=====================================================================

		{ sinBI2 | sin01, "Bronze Package(3시간)", "BI201", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI201", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin02, "Bronze Package(1일)", "BI202", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI202", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin03, "Bronze Package(7일)", "BI203", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI203", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin04, "Bronze Package(30일)", "BI204", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI204", 0, SIN_SOUND_SHELTOM },

		{ sinBI2 | sin05, "Siver Package(3시간)", "BI205", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI205", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin06, "Siver Package(1일)", "BI206", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI206", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin07, "Siver Package(7일)", "BI207", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI207", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin08, "Siver Package(30일)", "BI208", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI208", 0, SIN_SOUND_SHELTOM },

		{ sinBI2 | sin09, "Gold Package(3시간)", "BI209", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI209", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin10, "Gold Package(1일)", "BI210", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI210", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin11, "Gold Package(7일)", "BI211", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI211", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin12, "Gold Package(30일)", "BI212", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI212", 0, SIN_SOUND_SHELTOM },

		//===========2차 헤어 포션 ================성근추가060524 ========================================================================

		{ sinBI2 | sin13, "헤어틴트 포션(D형)", "BI213", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI213", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin14, "헤어틴트 포션(E형)", "BI214", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI214", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin15, "헤어틴트 포션(F형)", "BI215", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI215", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin16, "헤어틴트 포션(G형)", "BI216", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI216", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin17, "헤어틴트 포션(H형)", "BI217", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI217", 0, SIN_SOUND_POTION },

		//===========3차 헤어 포션 ================성근추가060809 ========================================================================

		{ sinBI2 | sin18, "헤어틴트 포션(I형)", "BI218", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI218", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin19, "헤어틴트 포션(J형)", "BI219", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI219", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin20, "헤어틴트 포션(K형)", "BI220", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI220", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin21, "헤어틴트 포션(L형)", "BI221", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI221", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin22, "헤어틴트 포션(M형)", "BI222", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI222", 0, SIN_SOUND_POTION },
		// pluto 추가 캐쉬 아이템
		{ sinBI2 | sin23, "Superior Package(3시간)", "BI223", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI223", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin24, "Superior Package(1일)", "BI224", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI224", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin25, "Superior Package(7일)", "BI225", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI225", 0, SIN_SOUND_SHELTOM },

		{ sinBI2 | sin26, "Bronze Package2(3시간)", "BI226", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI226", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin27, "Bronze Package2(1일)", "BI227", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI227", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin28, "Bronze Package2(7일)", "BI228", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI228", 0, SIN_SOUND_SHELTOM },

		{ sinBI2 | sin29, "Siver Package2(3시간)", "BI229", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI229", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin30, "Siver Package2(1일)", "BI230", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI230", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin31, "Siver Package2(7일)", "BI231", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI231", 0, SIN_SOUND_SHELTOM },

		{ sinBI2 | sin32, "Gold Package2(3시간)", "BI232", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI232", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin33, "Gold Package2(1일)", "BI233", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI233", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin34, "Gold Package2(7일)", "BI234", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI234", 0, SIN_SOUND_SHELTOM },

		{ sinBI2 | sin35, "Superior Package2(3시간)", "BI235", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI235", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin36, "Superior Package2(1일)", "BI236", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI236", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin37, "Superior Package2(7일)", "BI237", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI237", 0, SIN_SOUND_SHELTOM },

};
}

ItemCategory SpecialItems() noexcept
{
    return {entries, std::size(entries)};
}
}
