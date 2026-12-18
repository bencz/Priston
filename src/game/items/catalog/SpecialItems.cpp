#include "SpecialItems.h"
#include <iterator>

namespace Priston::Items
{
namespace
{
const sITEM entries[] = {

// sinBS1


		{ sinBS1 | sin01, "Bellato Stone(S)", "BS101", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BS101", 0, SIN_SOUND_SHELTOM },
		{ sinBS1 | sin02, "Bellato Stone(M)", "BS102", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BS102", 0, SIN_SOUND_SHELTOM },
		{ sinBS1 | sin03, "Bellato Stone(L)", "BS103", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BS103", 0, SIN_SOUND_SHELTOM },
// sinPR1


		{ sinPR1 | sin01, "Violet Ore", "PR101", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR101", 0, SIN_SOUND_SHELTOM },
		{ sinPR1 | sin02, "Silver Ore", "PR102", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR102", 0, SIN_SOUND_SHELTOM },
		{ sinPR1 | sin03, "Gold Ore", "PR103", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR103", 0, SIN_SOUND_SHELTOM },
		{ sinPR1 | sin04, "Light-Blue Ore", "PR104", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR104", 0, SIN_SOUND_SHELTOM },
		{ sinPR1 | sin05, "Deep-Blue Ore", "PR105", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR105", 0, SIN_SOUND_SHELTOM },
		{ sinPR1 | sin06, "Orange Ore", "PR106", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR106", 0, SIN_SOUND_SHELTOM },
		{ sinPR1 | sin07, "Red Ore", "PR107", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR107", 0, SIN_SOUND_SHELTOM },
		{ sinPR1 | sin08, "Green Ore", "PR108", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR108", 0, SIN_SOUND_SHELTOM },
// sinPR2


		{ sinPR2 | sin01, "Violet Crystal", "PR201", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR201", 0, SIN_SOUND_SHELTOM },
		{ sinPR2 | sin02, "Silver Crystal", "PR202", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR202", 0, SIN_SOUND_SHELTOM },
		{ sinPR2 | sin03, "Gold Crystal", "PR203", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR203", 0, SIN_SOUND_SHELTOM },
		{ sinPR2 | sin04, "Light-Blue Crystal", "PR204", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR204", 0, SIN_SOUND_SHELTOM },
		{ sinPR2 | sin05, "Deep-Blue Crystal", "PR205", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR205", 0, SIN_SOUND_SHELTOM },
		{ sinPR2 | sin06, "Orange Crystal", "PR206", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR206", 0, SIN_SOUND_SHELTOM },
		{ sinPR2 | sin07, "Red Crystal", "PR207", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR207", 0, SIN_SOUND_SHELTOM },
		{ sinPR2 | sin08, "Green Crystal", "PR208", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR208", 0, SIN_SOUND_SHELTOM },
		{ sinPR2 | sin09, "Snow Crystal", "PR209", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR209", 0, SIN_SOUND_SHELTOM }, // 장별
		{ sinPR2 | sin10, "Snowflower", "PR210", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR210", 0, SIN_SOUND_SHELTOM }, // 장별
		{ sinPR2 | sin11, "White Tears", "PR211", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR211", 0, SIN_SOUND_SHELTOM }, // 장별
		{ sinPR2 | sin12, "Rusty Crystal", "PR212", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR212", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
		{ sinPR2 | sin13, "Gemstone", "PR213", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR213", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
		{ sinPR2 | sin14, "Black Crystal", "PR214", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR214", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
// sinPR3


		{ sinPR3 | sin01, "Violet Rune(A)", "PR301", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR301", 0, SIN_SOUND_SHELTOM },
		{ sinPR3 | sin02, "Silver Rune(A)", "PR302", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR302", 0, SIN_SOUND_SHELTOM },
		{ sinPR3 | sin03, "Gold Rune(A)", "PR303", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR303", 0, SIN_SOUND_SHELTOM },
		{ sinPR3 | sin04, "Light-Blue Rune(A)", "PR304", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR304", 0, SIN_SOUND_SHELTOM },
		{ sinPR3 | sin05, "Deep-Blue Rune(A)", "PR305", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR305", 0, SIN_SOUND_SHELTOM },
		{ sinPR3 | sin06, "Orange Rune(A)", "PR306", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR306", 0, SIN_SOUND_SHELTOM },
		{ sinPR3 | sin07, "Red Rune(A)", "PR307", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR307", 0, SIN_SOUND_SHELTOM },
		{ sinPR3 | sin08, "Green Rune(A)", "PR308", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR308", 0, SIN_SOUND_SHELTOM },
		{ sinPR3 | sin09, "Snow Rune(A)", "PR309", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR309", 0, SIN_SOUND_SHELTOM }, // 장별
		{ sinPR3 | sin10, "Flower Rune(A)", "PR310", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR310", 0, SIN_SOUND_SHELTOM }, // 장별
		{ sinPR3 | sin11, "White Rune(A)", "PR311", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR311", 0, SIN_SOUND_SHELTOM }, // 장별
		{ sinPR3 | sin12, "Illusion Rune(A)", "PR312", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR312", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
		{ sinPR3 | sin13, "Ideal Rune(A)", "PR313", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR313", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
		{ sinPR3 | sin14, "Brake Rune(A)", "PR314", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR314", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
// sinPR4


		{ sinPR4 | sin01, "Violet Rune(B)", "PR401", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR401", 0, SIN_SOUND_SHELTOM },
		{ sinPR4 | sin02, "Silver Rune(B)", "PR402", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR402", 0, SIN_SOUND_SHELTOM },
		{ sinPR4 | sin03, "Gold Rune(B)", "PR403", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR403", 0, SIN_SOUND_SHELTOM },
		{ sinPR4 | sin04, "Light-Blue Rune(B)", "PR404", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR404", 0, SIN_SOUND_SHELTOM },
		{ sinPR4 | sin05, "Deep-Blue Rune(B)", "PR405", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR405", 0, SIN_SOUND_SHELTOM },
		{ sinPR4 | sin06, "Orange Rune(B)", "PR406", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR406", 0, SIN_SOUND_SHELTOM },
		{ sinPR4 | sin07, "Red Rune(B)", "PR407", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR407", 0, SIN_SOUND_SHELTOM },
		{ sinPR4 | sin08, "Green Rune(B)", "PR408", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR408", 0, SIN_SOUND_SHELTOM },
		{ sinPR4 | sin09, "Snow Rune(B)", "PR409", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR409", 0, SIN_SOUND_SHELTOM }, // 장별
		{ sinPR4 | sin10, "Flower Rune(B)", "PR410", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR410", 0, SIN_SOUND_SHELTOM }, // 장별
		{ sinPR4 | sin11, "White Rune(B)", "PR411", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR411", 0, SIN_SOUND_SHELTOM }, // 장별
		{ sinPR4 | sin12, "Illusion Rune(B)", "PR412", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR412", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
		{ sinPR4 | sin13, "Ideal Rune(B)", "PR413", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR413", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
		{ sinPR4 | sin14, "Brake Rune(B)", "PR414", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_SEEL, "PR414", 0, SIN_SOUND_SHELTOM }, // 장별 - 대장장이의 혼
// sinQT1


		//퀘스트 아이템
		{ sinQT1 | sin01, "Mane", "QT101", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT101", 0, SIN_SOUND_Armlet },
		{ sinQT1 | sin02, "Tail", "QT102", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT102", 0, SIN_SOUND_Armlet },
		{ sinQT1 | sin03, "Horn", "QT103", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT103", 0, SIN_SOUND_Armlet },

		//MakeResultItem
		{ sinQT1 | sin04, "Royaljelly", "QT104", ITEMSIZE * 2, ITEMSIZE * 2, "Make", ITEM_CLASS_QUEST, "QT104", 0, SIN_SOUND_MAGICIAL },
		{ sinQT1 | sin05, "Hair Tonic", "QT105", ITEMSIZE * 2, ITEMSIZE * 2, "Make", ITEM_CLASS_QUEST, "QT105", 0, SIN_SOUND_MAGICIAL },
		{ sinQT1 | sin06, "Vamp", "QT106", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT106", 0, SIN_SOUND_SHELTOM },

		//LevelQuest
		{ sinQT1 | sin07, "Roitra", "QT107", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT107", 0, SIN_SOUND_MAGICIAL },
		{ sinQT1 | sin08, "Tears of Kalia", "QT108", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT108", 0, SIN_SOUND_MAGICIAL },
		{ sinQT1 | sin09, "GoldenVamp", "QT109", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT109", 0, SIN_SOUND_SHELTOM },
		{ sinQT1 | sin10, "SilverVamp", "QT110", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT110", 0, SIN_SOUND_SHELTOM },
		{ sinQT1 | sin11, "BronzeVamp", "QT111", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT111", 0, SIN_SOUND_SHELTOM },
		{ sinQT1 | sin12, "A Reference", "QT112", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT112", 0, SIN_SOUND_Armlet },
		{ sinQT1 | sin13, "Royal Amulet", "QT113", ITEMSIZE * 1, ITEMSIZE * 1, "Quest", ITEM_CLASS_QUEST, "QT113", 0, SIN_SOUND_RING },

		//초보 퀘스트
		{ sinQT1 | sin14, "Loaf Suger", "QT114", ITEMSIZE * 1, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT114", 0, SIN_SOUND_SHELTOM },
		{ sinQT1 | sin15, "Cream Cake", "QT115", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT115", 0, SIN_SOUND_Armlet },
		{ sinQT1 | sin16, "Hammer", "QT116", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT116", 0, SIN_SOUND_RING },

		// Tier-5 job change quest
		{ sinQT1 | sin25, "MoonStone", "QT125", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT125", 0, SIN_SOUND_RING },
		{ sinQT1 | sin26, "Gem Of Hestian", "QT126", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT126", 0, SIN_SOUND_RING },
		{ sinQT1 | sin27, "Cursed Ring", "QT127", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT127", 0, SIN_SOUND_RING },
		{ sinQT1 | sin28, "Concentrated Magic Crystal", "QT128", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT128", 0, SIN_SOUND_RING },
		{ sinQT1 | sin29, "Purified Engagement ring", "QT129", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT129", 0, SIN_SOUND_RING },
		{ sinQT1 | sin30, "Questionable Document", "QT130", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT130", 0, SIN_SOUND_RING },
		{ sinQT1 | sin31, "Salon's Report", "QT131", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT131", 0, SIN_SOUND_RING },
		{ sinQT1 | sin32, "Unstable Magic Crystal", "QT132", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT132", 0, SIN_SOUND_RING },
		{ sinQT1 | sin33, "Destruction Bomb", "QT133", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT133", 0, SIN_SOUND_RING },
		{ sinQT1 | sin36, "Concentrated Soul", "QT136", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT136", 0, SIN_SOUND_RING },
		{ sinQT1 | sin37, "Crystal Of TSoldier Soul", "QT137", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT137", 0, SIN_SOUND_RING },
		{ sinQT1 | sin38, "Crystal Of TElite Soul", "QT138", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT138", 0, SIN_SOUND_RING },
		{ sinQT1 | sin39, "Crystal Of Acero Soul", "QT139", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT139", 0, SIN_SOUND_RING },
		{ sinQT1 | sin40, "Crystal Of Chalybs Soul", "QT140", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT140", 0, SIN_SOUND_RING },
		{ sinQT1 | sin41, "Concentrated Demon Soul", "QT141", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT141", 0, SIN_SOUND_RING },
		{ sinQT1 | sin42, "Magic Jail", "QT142", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT142", 0, SIN_SOUND_RING },
		{ sinQT1 | sin43, "Top-secret Document", "QT143", ITEMSIZE * 2, ITEMSIZE * 2, "Quest", ITEM_CLASS_QUEST, "QT143", 0, SIN_SOUND_RING },
// sinSP1



		//이벤트 아이템 (송편)
		{ sinSP1 | sin01, "Medium SongPyun", "SP101", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP101", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin02, "Large SongPyun", "SP102", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP102", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin03, "Turkey", "SP103", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP103", 0, SIN_SOUND_Armlet },
		// pluto 선물상자
		{ sinSP1 | sin05, "Easter Egg (A)", "SP105", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin06, "Easter Egg (B)", "SP106", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin07, "Easter Egg (C)", "SP107", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin08, "Easter Egg (D)", "SP108", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin09, "Easter Egg (E)", "SP109", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin10, "Easter Egg (F)", "SP110", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP105", 0, SIN_SOUND_Armlet },
		// 수박 아이템 추가	
		{ sinSP1 | sin15, "Pumpkin", "SP115", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP115", 0, SIN_SOUND_Armlet },
		//		{sinSP1|sin16  ,"Couple Ring"			,"SP116",  ITEMSIZE*1, ITEMSIZE*1,"Event",ITEM_CLASS_ECORE,"SP116" ,0,SIN_SOUND_Armlet},

		// 박재원 - 밤하늘의 소원이벤트
		{ sinSP1 | sin26, "Star", "SP126", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP126", 0, SIN_SOUND_Armlet },

		// 박재원 - 알파벳 조합 이벤트
		{ sinSP1 | sin27, "P", "SP127", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP127", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin28, "R", "SP128", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP128", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin29, "I", "SP129", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP129", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin30, "S", "SP130", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP130", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin31, "T", "SP131", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP131", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin32, "O", "SP132", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP132", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin33, "N", "SP133", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP133", 0, SIN_SOUND_Armlet },

		// 박재원 - 호랑이 캡슐 추가
		{ sinSP1 | sin34, "Tiger Capsule", "SP134", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "SP134", 0, SIN_SOUND_Armlet },

		{ sinSP1 | sin35, "Chocolate", "SP135", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP135", 0, SIN_SOUND_Armlet },
		// 장별 - 캔디데이즈
		{ sinSP1 | sin36, "Candy", "SP136", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP136", 0, SIN_SOUND_Armlet },
		// 장별 - 매지컬그린
		{ sinSP1 | sin37, "Jade", "SP137", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP137", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin38, "Emerald", "SP138", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP138", 0, SIN_SOUND_Armlet },

		// 장별 - 카라의 눈물
		{ sinSP1 | sin39, "Kara's Tears", "SP139", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP139", 0, SIN_SOUND_Armlet },

		// 박재원 - 2010 월드컵 이벤트(축구공 포션)
		{ sinSP1 | sin40, "Soccer Ball Potion", "SP140", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP140", 0, SIN_SOUND_Armlet },

		// 장별 - 수박 아이템
		{ sinSP1 | sin42, "watermelon", "SP142", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SP142", 0, SIN_SOUND_Armlet },

		// 장별 - 영화 혈투
		{ sinSP1 | sin60, "Yeong", "SP160", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP160", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin61, "Hwa", "SP161", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP161", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin62, "Hyeol", "SP162", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP162", 0, SIN_SOUND_Armlet },
		{ sinSP1 | sin63, "Tu", "SP163", ITEMSIZE, ITEMSIZE, "Event", ITEM_CLASS_ECORE, "SP163", 0, SIN_SOUND_Armlet },
// sinQW1



		{ sinQW1 | sin01, "Metal Wing", "QW101", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW101", 0, SIN_SOUND_MAGICIAL }, //메탈
		{ sinQW1 | sin02, "Silver Wing", "QW102", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW102", 0, SIN_SOUND_MAGICIAL }, //실버
		{ sinQW1 | sin03, "Gold Wing", "QW103", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW103", 0, SIN_SOUND_MAGICIAL }, //골드
		{ sinQW1 | sin04, "Diamond Wing", "QW104", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW104", 0, SIN_SOUND_MAGICIAL }, //다이아
		{ sinQW1 | sin05, "Chaos Wing", "QW105", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW105", 0, SIN_SOUND_MAGICIAL }, //케이아스
		//로스트 아일랜드 성근 추가 
		{ sinQW1 | sin06, "Lost wing", "QW106", ITEMSIZE * 2, ITEMSIZE * 2, "Wing", ITEM_CLASS_ECORE, "QW106", 0, SIN_SOUND_MAGICIAL }, //익스트림윙
// sinGF1


		{ sinGF1 | sin01, "Star Gift", "GF101", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF101", 0, SIN_SOUND_Armlet },
		//{sinGF1|sin02 ,"Horn of Babel"			,"GF102",ITEMSIZE*2,ITEMSIZE*2,"Event",ITEM_CLASS_QUEST,"GF102",0,SIN_SOUND_Armlet},
		{ sinGF1 | sin03, "Nine Amulet", "GF103", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF103", 0, SIN_SOUND_Armlet },
		{ sinGF1 | sin04, "Tail Amulet", "GF104", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF104", 0, SIN_SOUND_Armlet },
		//반짝반짝 빛나는 가루 //크리스마스
		{ sinGF1 | sin05, "Star Dust", "GF105", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_QUEST, "GF105", 0, SIN_SOUND_Armlet },
		{ sinGF1 | sin06, "Shining Dust", "GF106", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_QUEST, "GF106", 0, SIN_SOUND_Armlet },

		// 장별 - 조사원을 찾아라
		{ sinGF1 | sin07, "Nine Amulet", "GF107", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF107", 0, SIN_SOUND_Armlet },
		{ sinGF1 | sin08, "Tail Amulet", "GF108", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_QUEST, "GF108", 0, SIN_SOUND_Armlet },

		//역겨운 진액 
		{ sinGF1 | sin02, "Horn of Babel", "GF102", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_QUEST, "GF102", 0, SIN_SOUND_POTION },
// sinPZ1



		//아이템 퍼즐 맞추기 이벤트  (끝날때꺼정 복주머니 인덱스 움지이면안됨)
		{ sinPZ1 | sin00, "Lucky Pouch", "PZ100", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ100", 0, SIN_SOUND_Armlet },


		//무기류 퍼즐
		{ sinPZ1 | sin01, "priestess 1", "PZ101", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ1 | sin02, "priestess 2", "PZ102", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ1 | sin03, "priestess 3", "PZ103", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ1 | sin04, "priestess 4", "PZ104", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ1 | sin05, "priestess 5", "PZ105", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ1 | sin06, "priestess 6", "PZ106", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ1 | sin07, "priestess 7", "PZ107", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ1 | sin08, "priestess 8", "PZ108", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
// sinPZ2


		//방어구 퍼즐
		{ sinPZ2 | sin01, "Knight 1", "PZ201", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ2 | sin02, "Knight 2", "PZ202", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ2 | sin03, "Knight 3", "PZ203", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ2 | sin04, "Knight 4", "PZ204", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ2 | sin05, "Knight 5", "PZ205", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ2 | sin06, "Knight 6", "PZ206", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ2 | sin07, "Knight 7", "PZ207", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
		{ sinPZ2 | sin08, "Knight 8", "PZ208", ITEMSIZE * 2, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "PZ101", 0, SIN_SOUND_Armlet },
// sinCH1


		//발렌타인데이 초콜릿 & 화이트데이 사탕
		{ sinCH1 | sin01, "Black Chocolet", "CH101", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "CH101", 0, SIN_SOUND_Armlet },
		{ sinCH1 | sin02, "White Chocolet", "CH102", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "CH102", 0, SIN_SOUND_Armlet },
		{ sinCH1 | sin03, "Heart Candy", "CH103", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "CH103", 0, SIN_SOUND_Armlet },
		{ sinCH1 | sin04, "Stick Candy", "CH104", ITEMSIZE * 1, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "CH104", 0, SIN_SOUND_Armlet },
// sinSD2


		//Sod2 발생아이템  (인벤토리로 들어오지않고 실시간으로 사용된다)
		{ sinSD2 | sin01, "Quake Seal", "SD201", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD201", 0, SIN_SOUND_Armlet },
		{ sinSD2 | sin02, "Stun Seal", "SD202", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD202", 0, SIN_SOUND_Armlet },
		{ sinSD2 | sin03, "Freeze Seal", "SD203", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD203", 0, SIN_SOUND_Armlet },
		{ sinSD2 | sin04, "Rabie Seal", "SD204", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD204", 0, SIN_SOUND_Armlet },
		{ sinSD2 | sin05, "Stygian Seal", "SD205", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD205", 0, SIN_SOUND_Armlet },
		{ sinSD2 | sin06, "Guardian Saint Seal", "SD206", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD206", 0, SIN_SOUND_Armlet },
		{ sinSD2 | sin07, "+5000 PT UP", "SD207", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "SD207", 0, SIN_SOUND_Armlet },
// sinBC1


		//공성전 발생 아이템(스크롤)
		{ sinBC1 | sin01, "Athanasia", "BC101", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC101", 0, SIN_SOUND_Armlet },
		{ sinBC1 | sin02, "Deadly Edge", "BC102", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC101", 0, SIN_SOUND_Armlet },
		{ sinBC1 | sin03, "Avail of Evade", "BC103", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC101", 0, SIN_SOUND_Armlet },
		{ sinBC1 | sin04, "Bolster Recovery", "BC104", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC101", 0, SIN_SOUND_Armlet },
		{ sinBC1 | sin05, "Restoration", "BC105", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC101", 0, SIN_SOUND_Armlet },

		{ sinBC1 | sin06, "defiance Stone", "BC106", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin07, "defiance Stone", "BC107", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin08, "defiance Stone", "BC108", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin09, "Might Stone", "BC109", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin10, "Might Stone", "BC110", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin11, "Might Stone", "BC111", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin12, "Might Stone", "BC112", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin13, "Might Stone", "BC113", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin14, "Might Stone", "BC114", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin15, "Might Stone", "BC115", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin16, "Might Stone", "BC116", ITEMSIZE * 2, ITEMSIZE * 2, "Event", ITEM_CLASS_ECORE, "BC102", 0, SIN_SOUND_SHELTOM },

		// 박재원 - 부스터 아이템(생명력, 기력, 근력)
		{ sinBC1 | sin21, "HP Booster (1h)", "BC121", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC121", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin22, "HP Booster (3h)", "BC122", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC122", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin23, "HP Booster (1d)", "BC123", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC123", 0, SIN_SOUND_SHELTOM },

		{ sinBC1 | sin24, "Mana Booster(1H)", "BC124", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC124", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin25, "MP Booster (3h)", "BC125", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC125", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin26, "MP Booster (1d)", "BC126", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC126", 0, SIN_SOUND_SHELTOM },

		{ sinBC1 | sin27, "Stamina Booster(1H)", "BC127", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC127", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin28, "RES Booster (3h)", "BC128", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC128", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin29, "RES Booster (1d)", "BC129", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC129", 0, SIN_SOUND_SHELTOM },

		// 장별 - 스킬 딜레이
		{ sinBC1 | sin30, "Skill Delay(1 Hour)", "BC130", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC130", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin31, "Skill Delay(3 Hours)", "BC131", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC131", 0, SIN_SOUND_SHELTOM },
		{ sinBC1 | sin32, "Skill Delay(1 Day)", "BC132", ITEMSIZE * 1, ITEMSIZE * 1, "Event", ITEM_CLASS_ECORE, "BC132", 0, SIN_SOUND_SHELTOM },
// sinBI1


		//프리미엄 부분 유료화 아이템========================================================================================== 
		{ sinBI1 | sin01, "Blue Stone", "BI101", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI101", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin02, "Red Stone", "BI102", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI102", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin03, "Green Stone", "BI103", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI103", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin04, "Rebirth Scroll", "BI104", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI104", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin05, "Eternal Life", "BI105", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI105", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin06, "Fatal Edge", "BI106", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI106", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin07, "Avert Scroll", "BI107", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI107", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin08, "Teleport Core", "BI108", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI108", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin09, "Bighead Potion", "BI109", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI109", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin10, "Aging Stone", "BI110", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI110", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin11, "Copper Ore", "BI111", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI111", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin12, "Third Eyes", "BI112", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI112", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin13, "EXPup30% Potion", "BI113", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI113", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin14, "Third Eyes", "BI114", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI114", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin15, "EXPup30% Potion", "BI115", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI115", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin16, "Hairtint Potion(A)", "BI116", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI116", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin17, "Hairtint Potion(B)", "BI117", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI117", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin18, "Hairtint Potion(C)", "BI118", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI118", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin19, "Vampiric Cuspid(3H)", "BI119", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI119", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin20, "Vampiric Cuspid(1Day)", "BI120", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI120", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin21, "Mana Recharging Potion(3H)", "BI121", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI121", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin22, "Mana Recharging Potion(1Day)", "BI122", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI122", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin23, "Firecracker", "BI123", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI123", 0, SIN_SOUND_POTION },

		//==================== 베트남요청  경험치포션 ( 50 % ) ============= 성근 =================================================

		{ sinBI1 | sin24, /* 경험치증가 포션(50% 1일) */ "EXPup50%Potion(1Day)", "BI124", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI124", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin25, /* 경험치증가 포션(50% 7일) */ "EXPup50%Potion(7Day)", "BI125", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI125", 0, SIN_SOUND_POTION },

		// pluto 추가 캐쉬 아이템
		{ sinBI1 | sin26, "Bronze Package(1Day)", "BI126", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI126", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin27, "Bronze Package(7Day)", "BI127", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI127", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin28, "Mana Reduce Potion(1day)", "BI128", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI128", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin29, "Mana Reduce Potion(7days)", "BI129", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI129", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin30, "Silver Package(1Day)", "BI130", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI130", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin31, "Silver Package(7Day)", "BI131", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI131", 0, SIN_SOUND_POTION },
		// pluto 펫(해외)
		{ sinBI1 | sin32, "Phenix(1Day)", "BI132", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI132", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin33, "Phenix(7Days)", "BI133", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI132", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin34, "Phenix(3Hours)", "BI134", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI132", 0, SIN_SOUND_POTION },

		//		{sinBI1|sin35 ,"Gold Package(7Day)"         ,"BI135",ITEMSIZE*2,ITEMSIZE*1,"Premium",ITEM_CLASS_ECORE,"BI135",0,SIN_SOUND_COIN},
		//		{sinBI1|sin36 ,"Aging Master(A)"        ,"BI136",ITEMSIZE*2,ITEMSIZE*1,"Premium",ITEM_CLASS_ECORE,"BI135",0,SIN_SOUND_COIN},
		//		{sinBI1|sin37 ,"Aging Master(B)"        ,"BI137",ITEMSIZE*2,ITEMSIZE*1,"Premium",ITEM_CLASS_ECORE,"BI135",0,SIN_SOUND_COIN},
		//		{sinBI1|sin38 ,"Aging Master(C)"       ,"BI138",ITEMSIZE*2,ITEMSIZE*1,"Premium",ITEM_CLASS_ECORE,"BI135",0,SIN_SOUND_COIN},

		// 박재원 - 에이징 마스터 아이템 추가
		{ sinBI1 | sin36, "Aging Master(A)", "BI136", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI136", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin37, "Aging Master(B)", "BI137", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI137", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin38, "Aging Master(C)", "BI138", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI138", 0, SIN_SOUND_POTION },
		// 박재원 - 스킬 마스터 아이템 추가
		{ sinBI1 | sin39, "Skill Master(1st)", "BI139", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI139", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin40, "Skill Master(2nd)", "BI140", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI140", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin41, "Skill Master(3rd)", "BI141", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI141", 0, SIN_SOUND_POTION },
		// 박재원 - 이동 상점 아이템
		{ sinBI1 | sin42, "Abrir, NPC Ferreiro", "BI142", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI142", 0, SIN_SOUND_POTION },
		// 박재원 - 경험치증가 포션(100% 1일, 7일 추가)
		{ sinBI1 | sin43, /* 경험치증가 포션(100% 1일) */ "EXPup100% Potion(1day)", "BI143", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI143", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin44, /* 경험치증가 포션(100% 7일) */ "EXPup100% Potion(7day)", "BI144", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI144", 0, SIN_SOUND_POTION },
		// 박재원 - 캐릭터 속성별 스탯 초기화 아이템(5종 - 힘, 정신력, 재능, 민첩성, 건강)
		{ sinBI1 | sin45, "Strength Stone", "BI145", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI145", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin46, "Spirit Stone", "BI146", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI146", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin47, "Talent Stone", "BI147", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI147", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin48, "Agile Stone", "BI148", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI148", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin49, "Health Stone", "BI149", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI149", 0, SIN_SOUND_SHELTOM },
		// 박재원 - 경험치증가 포션(100% 1일, 30일 추가)
		{ sinBI1 | sin50, /* 경험치증가 포션(100% 30일) */ "EXPup100% Potion(30day)", "BI150", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI150", 0, SIN_SOUND_POTION },
		// 박재원 - 픽닉스 펫(30일) 추가
		{ sinBI1 | sin51, "Phenix(30Days)", "BI151", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI151", 0, SIN_SOUND_POTION },
		// 박재원 - 빌링 도우미 펫 추가
		{ sinBI1 | sin52, "Terry(30Day)", "BI152", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI152", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin53, "Nepsys", "BI153", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI153", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin54, "Io", "BI154", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI154", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin55, "Mute", "BI155", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI155", 0, SIN_SOUND_POTION },

		// 박재원 - 엘더 코퍼 오어, 슈퍼 에이징 스톤 추가
		{ sinBI1 | sin60, "Elder Copper Ore", "BI160", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI160", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin61, "Super Aging Stone", "BI161", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI161", 0, SIN_SOUND_SHELTOM },

		// 박재원 - 에이징 마스터(2차) 아이템 추가
		{ sinBI1 | sin62, "Aging Master(D)", "BI162", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI162", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin63, "Aging Master(E)", "BI163", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI163", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin64, "Aging Master(F)", "BI164", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI164", 0, SIN_SOUND_POTION },

		// 장별 - 빌링 도우미 펫 추가(7일)
		{ sinBI1 | sin65, "Terry(7Days)", "BI165", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI165", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin66, "Nepsys(7Days)", "BI166", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI166", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin67, "Io(7Days)", "BI167", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI167", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin68, "Mute(7Days)", "BI168", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI168", 0, SIN_SOUND_POTION },


		// 장별 - 빌링 도우미 펫 추가
		{ sinBI1 | sin69, "Terry(1Day)", "BI169", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI169", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin70, "Nepsys(1Day)", "BI170", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI170", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin71, "Io(1Day)", "BI171", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI171", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin72, "Mute(1Day)", "BI172", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI172", 0, SIN_SOUND_POTION },

		{ sinBI1 | sin73, "Terry(1 Hour)", "BI173", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI173", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin74, "Nepsys(1 Hour)", "BI174", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI174", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin75, "Io(1 Hour)", "BI175", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI175", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin76, "Mute(1 Hour)", "BI176", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI176", 0, SIN_SOUND_POTION },

		// 장별 - 피닉스펫(1시간)
		{ sinBI1 | sin77, "Phoenix(1H)", "BI177", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI177", 0, SIN_SOUND_POTION },

		// 장별 - 써드 아이즈
		{ sinBI1 | sin78, "Third Eyes(1H)", "BI178", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI178", 0, SIN_SOUND_SHELTOM },

		// 장별 - 경험치증가포션(1시간)
		{ sinBI1 | sin79, "EXPup Potion(1H)", "BI179", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI179", 0, SIN_SOUND_POTION },

		// 장별 - 경험치증가 포션(100% 1시간)
		{ sinBI1 | sin80, /* 경험치 2배 증가약(1시간) */ "EXPup100% Potion(1H)", "BI180", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI180", 0, SIN_SOUND_POTION },

		// 장별 - 뱀피릭 커스핏(1시간)
		{ sinBI1 | sin81, "Vampiric Cuspid(1H)", "BI181", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI181", 0, SIN_SOUND_POTION },

		// 장별 - 마나 리차징 포션(1시간)
		{ sinBI1 | sin82, /* 마나 리차징 포션(1시간) */ "Mana Recharging Potion(1H)", "BI182", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI182", 0, SIN_SOUND_POTION },

		// 장별 - 마나 리듀스(1시간)
		{ sinBI1 | sin83, /* 마나 리듀스 포션(1시간) */ "Mana Reduce Potion(1H)", "BI183", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI183", 0, SIN_SOUND_POTION },

		// 장별 - 그라비티 스크롤
		{ sinBI1 | sin84, "Gravity Stone", "BI184", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI184", 0, SIN_SOUND_POTION },

		// 장별 - 슈퍼 에이징 스톤 1.5
		{ sinBI1 | sin85, "Superior CopperOre", "BI185", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI185", 0, SIN_SOUND_SHELTOM },

		// 장별 - 뱀피릭 커스핏 EX
		{ sinBI1 | sin86, /* 슈퍼 뱀피릭 커스핏(1시간) */ "Super Vampiric Cuspid(1H)", "BI186", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI186", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin87, /* 슈퍼 뱀피릭 커스핏(3시간) */ "Super Vampiric Cuspid(3H)", "BI187", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI187", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin88, /* 슈퍼 뱀피릭 커스핏(1일) */ "Super Vampiric Cuspid(1Day)", "BI188", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI188", 0, SIN_SOUND_POTION },

		// 석지용 - 믹스쳐 리셋 스톤
		{ sinBI1 | sin89, "Mixture Reset Stone", "BI189", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI189", 0, SIN_SOUND_SHELTOM },

		// 박재원 - 리스펙 스톤
		{ sinBI1 | sin90, "RespecStone", "BI190", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI190", 0, SIN_SOUND_POTION },

		// 박재원 - 근력 리듀스 폰션(1일, 7일)
		{ sinBI1 | sin91, "Stamina Reduce Potion(1Day)", "BI191", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI191", 0, SIN_SOUND_POTION },
		{ sinBI1 | sin92, "Stamina Reduce Potion(7Day)", "BI192", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI192", 0, SIN_SOUND_POTION },

		// 석지용 - 필드 코어
		{ sinBI1 | sin93, "Field Core(1 Day)", "BI193", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI193", 0, SIN_SOUND_SHELTOM },
		{ sinBI1 | sin94, "Field Core(7 Days)", "BI194", ITEMSIZE * 2, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI194", 0, SIN_SOUND_SHELTOM },
// sinBI2



		//========= 패키지 캐쉬 아이템============성근추가060515=====================================================================

		{ sinBI2 | sin01, "Bronze Package(3H)", "BI201", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI201", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin02, "Bronze Package(1Day)", "BI202", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI202", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin03, "Bronze Package(7Day)", "BI203", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI203", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin04, "Bronze Package(30Day)", "BI204", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI204", 0, SIN_SOUND_SHELTOM },

		{ sinBI2 | sin05, "Silver Package(3H)", "BI205", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI205", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin06, "Silver Package(1Day)", "BI206", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI206", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin07, "Silver Package(7Day)", "BI207", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI207", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin08, "Silver Package(30Day)", "BI208", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI208", 0, SIN_SOUND_SHELTOM },

		{ sinBI2 | sin09, "Gold Package(3H)", "BI209", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI209", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin10, "Gold Package(1Day)", "BI210", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI210", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin11, "Gold Package(7Day)", "BI211", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI211", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin12, "Gold Package(30Day)", "BI212", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI212", 0, SIN_SOUND_SHELTOM },

		//===========2차 헤어 포션 ================성근추가060524 ========================================================================

		{ sinBI2 | sin13, "Hairtint Potion(D)", "BI213", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI213", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin14, "Hairtint Potion(E)", "BI214", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI214", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin15, "Hairtint Potion(F)", "BI215", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI215", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin16, "Hairtint Potion(G)", "BI216", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI216", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin17, "Hairtint Potion(H)", "BI217", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI217", 0, SIN_SOUND_POTION },

		//===========3차 헤어 포션 ================성근추가060809 ========================================================================

		{ sinBI2 | sin18, "Hairtint Potion(I)", "BI218", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI218", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin19, "Hairtint Potion(J)", "BI219", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI219", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin20, "Hairtint Potion(K)", "BI220", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI220", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin21, "Hairtint Potion(L)", "BI221", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI221", 0, SIN_SOUND_POTION },
		{ sinBI2 | sin22, "Hairtint Potion(M)", "BI222", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI222", 0, SIN_SOUND_POTION },
		// pluto 추가 캐쉬 아이템
		{ sinBI2 | sin23, "Superior Package(3H)", "BI223", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI223", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin24, "Superior Package(1Day)", "BI224", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI224", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin25, "Superior Package(7Day)", "BI225", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI225", 0, SIN_SOUND_SHELTOM },

		{ sinBI2 | sin26, "Superior Chest (30d)", "BI226", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI226", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin27, "Bronze Package2(1 Day)", "BI227", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI227", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin28, "Bronze Package2(7 Days)", "BI228", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI228", 0, SIN_SOUND_SHELTOM },

		{ sinBI2 | sin29, "Silver Package2(3 Hours)", "BI229", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI229", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin30, "Silver Package2(1 Day)", "BI230", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI230", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin31, "Silver Package2(7 Days)", "BI231", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI231", 0, SIN_SOUND_SHELTOM },

		{ sinBI2 | sin32, "Gold Package2(3 Hours)", "BI232", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI232", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin33, "Gold Package2(1 Day)", "BI233", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI233", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin34, "Gold Package2(7 Days)", "BI234", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI234", 0, SIN_SOUND_SHELTOM },

		{ sinBI2 | sin35, "Superior Package2(3 Hours)", "BI235", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI235", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin36, "Superior Package2(1 Day)", "BI236", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI236", 0, SIN_SOUND_SHELTOM },
		{ sinBI2 | sin37, "Superior Package2(7 Days)", "BI237", ITEMSIZE * 1, ITEMSIZE * 1, "Premium", ITEM_CLASS_ECORE, "BI237", 0, SIN_SOUND_SHELTOM },

};
}

ItemCategory SpecialItems() noexcept
{
    return {entries, std::size(entries)};
}
}
