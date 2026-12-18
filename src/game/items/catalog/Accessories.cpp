#include "Accessories.h"
#include <iterator>

namespace Priston::Items
{
namespace
{
const sITEM entries[] = {

// sinOA1


		/*------------------------*
		*	?????? (Amulet , Ring .. )					  	
		*-------------------------*/		
		//Amulet A1
		{sinOA1|sin01  ,"Round Amulet "		,"OA101",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa101" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin02  ,"Round Amulet #1"	,"OA102",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa102" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin03  ,"Round Amulet #2"	,"OA103",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa103" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin04  ,"Round Amulet #3"	,"OA104",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa104" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin05  ,"Gem Amulet "		,"OA105",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa105" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin06  ,"Gem Amulet #1"		,"OA106",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa106" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin07  ,"Gem Amulet #2"		,"OA107",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa107" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin08  ,"Gem Amulet #3"		,"OA108",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa108" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin09  ,"Magic Amulet "		,"OA109",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa109" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin10  ,"Magic Amulet #1"	,"OA110",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa110" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin11  ,"Magic Amulet #2"	,"OA111",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa111" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin12  ,"Magic Amulet #3"	,"OA112",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa112" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin13  ,"Rune Amulet "		,"OA113",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa113" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin14  ,"Rune Amulet #1"	,"OA114",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa114" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin15  ,"Rune Amulet #2"	,"OA115",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa115" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin16  ,"Rune Amulet #3"	,"OA116",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa116" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin17  ,"Sealed Amulet "	,"OA117",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa117" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin18  ,"Sealed Amulet #1"	,"OA118",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa118" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin19  ,"Sealed Amulet #2"	,"OA119",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa119" ,0,SIN_SOUND_AMULET},
		{sinOA1|sin20  ,"Sealed Amulet #3"	,"OA120",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa120" ,0,SIN_SOUND_AMULET},

		//100???? 
		{sinOA1|sin21  ,"Mystic Amulet",     "OA121",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa121" ,0,SIN_SOUND_AMULET},

		// ?? - ???? ???
		{sinOA1|sin22  ,"Mystic Amulet +1",  "OA122",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa122" ,0,SIN_SOUND_AMULET},

		//유니크
		{ sinOA1 | sin30, "Kelvezu Amulet", "OA130", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa130", 0, SIN_SOUND_AMULET },

		// 박재원 - 산타 아뮬렛 추가
		{ sinOA1 | sin32, "Santa Amulet", "OA132", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa132", 0, SIN_SOUND_AMULET },

		// 박재원 - 이벤트 아뮬렛 추가(7일)
		{ sinOA1 | sin33, "Event Amulet", "OA133", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa133", 0, SIN_SOUND_AMULET },

		// 박재원 - 이벤트 아뮬렛 추가(1시간)
		{ sinOA1 | sin34, "Colar Enigma +2", "OA134", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa133", 0, SIN_SOUND_AMULET },

		// 박재원 - 이벤트 아뮬렛 추가(1일)
		{ sinOA1 | sin35, "Colar Enigma +3", "OA135", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa133", 0, SIN_SOUND_AMULET },

		// 장별 - 눈꽃 목걸이 추가(7일) 
		{ sinOA1 | sin36, "Colar Voraz", "OA136", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa136", 0, SIN_SOUND_AMULET },

		// 장별 - 하트 아뮬렛 추가(7일) // 장별 - 캔디데이즈
		{ sinOA1 | sin37, "Heart Amulet(7 Days)", "OA137", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa137", 0, SIN_SOUND_AMULET },

		//장별 - 복날 이벤트 아뮬렛 추가
		{ sinOA1 | sin38, "Samgyetang Amulet", "OA138", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa138", 0, SIN_SOUND_AMULET },

		// 장별 - 소울스톤 아뮬렛 추가
		{ sinOA1 | sin39, "Muffin Amulet", "OA139", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa139", 0, SIN_SOUND_AMULET },
		{ sinOA1 | sin40, "Sliver Amulet", "OA140", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa140", 0, SIN_SOUND_AMULET },
		{ sinOA1 | sin41, "Metron Amulet", "OA141", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa141", 0, SIN_SOUND_AMULET },
		{ sinOA1 | sin42, "Grotesque Amulet", "OA142", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa142", 0, SIN_SOUND_AMULET },
        { sinOA1 | sin23, "Mystic Amulet +2", "OA123", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_AMULET, "oa123", 0, SIN_SOUND_AMULET },
        { sinOA1 | sin24, "Mystic Amulet +3", "OA124", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_AMULET, "oa124", 0, SIN_SOUND_AMULET },
        { sinOA1 | sin25, "Guidance Amulet", "OA125", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_AMULET, "oa125", 0, SIN_SOUND_AMULET },
        { sinOA1 | sin26, "Guidance Amulet +1", "OA126", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_AMULET, "oa126", 0, SIN_SOUND_AMULET },
        { sinOA1 | sin29, "Yagditha Amulet", "OA129", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_AMULET, "oa129", 0, SIN_SOUND_AMULET },
        { sinOA1 | sin44, "Tulla Amulet", "OA144", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_AMULET, "oa144", 0, SIN_SOUND_AMULET },
// sinOA2


		//Armlet A2
		{ sinOA2 | sin01, "Leather Armlets", "OA201", ITEMSIZE * 2, ITEMSIZE * 1, "Accessory", ITEM_CLASS_ARMLET, "oa201", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin02, "Long Armlets", "OA202", ITEMSIZE * 2, ITEMSIZE * 1, "Accessory", ITEM_CLASS_ARMLET, "oa202", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin03, "Wide Armlets", "OA203", ITEMSIZE * 2, ITEMSIZE * 1, "Accessory", ITEM_CLASS_ARMLET, "oa203", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin04, "Fold Armlets", "OA204", ITEMSIZE * 2, ITEMSIZE * 1, "Accessory", ITEM_CLASS_ARMLET, "oa204", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin05, "Scale Armlets", "OA205", ITEMSIZE * 2, ITEMSIZE * 1, "Accessory", ITEM_CLASS_ARMLET, "oa205", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin06, "Elven Armlets", "OA206", ITEMSIZE * 2, ITEMSIZE * 1, "Accessory", ITEM_CLASS_ARMLET, "oa206", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin07, "Solid Armlets", "OA207", ITEMSIZE * 2, ITEMSIZE * 1, "Accessory", ITEM_CLASS_ARMLET, "oa207", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin08, "Mechanic Armlets", "OA208", ITEMSIZE * 2, ITEMSIZE * 1, "Accessory", ITEM_CLASS_ARMLET, "oa208", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin09, "Winged Armlets", "OA209", ITEMSIZE * 2, ITEMSIZE * 1, "Accessory", ITEM_CLASS_ARMLET, "oa209", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin10, "Great Bracelet", "OA210", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa210", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin11, "Steel Bracelet", "OA211", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa211", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin12, "Magicial Bracelet", "OA212", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa212", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin13, "Spiked Bracelet", "OA213", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa213", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin14, "Justice Bracelet", "OA214", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa214", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin15, "Minotaur Bracelet", "OA215", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa215", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin16, "Metal Bracelet", "OA216", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa216", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin17, "Titan Bracelet", "OA217", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa217", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin18, "Saint Bracelet", "OA218", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa218", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin19, "Wyvern Bracelet", "OA219", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa219", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin20, "Dragon Bracelet", "OA220", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa220", 0, SIN_SOUND_Armlet },

		//100렙제
		{ sinOA2 | sin21, "Inferno Bracelets", "OA221", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa221", 0, SIN_SOUND_Armlet },

		// pluto 제작 아이템
		{ sinOA2 | sin22, "Phoenix Bracelets", "OA222", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa222", 0, SIN_SOUND_Armlet },

		{ sinOA2 | sin23, "Frenzy Bracelets", "OA223", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa223", 0, SIN_SOUND_Armlet },

		// 박재원 - 슈퍼 암릿 아이템 추가
		{ sinOA2 | sin31, "Super Armlets(7Days)", "OA231", ITEMSIZE * 2, ITEMSIZE * 1, "Accessory", ITEM_CLASS_ARMLET, "oa231", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin32, "Super Armlets(30Days)", "OA232", ITEMSIZE * 2, ITEMSIZE * 1, "Accessory", ITEM_CLASS_ARMLET, "oa232", 0, SIN_SOUND_Armlet },
		// 장별 - 슈퍼 암릿(1일)
		{ sinOA2 | sin33, "Super Armlets(1 Day)", "OA233", ITEMSIZE * 2, ITEMSIZE * 1, "Accessory", ITEM_CLASS_ARMLET, "oa233", 0, SIN_SOUND_Armlet },
		{ sinOA2 | sin34, "Super Armlets(1H)", "OA234", ITEMSIZE * 2, ITEMSIZE * 1, "Accessory", ITEM_CLASS_ARMLET, "oa234", 0, SIN_SOUND_Armlet },
        { sinOA2 | sin24, "Cronus Bracelets", "OA224", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa224", 0, SIN_SOUND_Armlet },
        { sinOA2 | sin25, "Mythology Bracelets", "OA225", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa225", 0, SIN_SOUND_Armlet },
        { sinOA2 | sin26, "Deadly Bracelets", "OA226", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa226", 0, SIN_SOUND_Armlet },
        { sinOA2 | sin27, "Flame Bracelets", "OA227", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa227", 0, SIN_SOUND_Armlet },
        { sinOA2 | sin28, "Verus Bracelets", "OA228", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa228", 0, SIN_SOUND_Armlet },
        { sinOA2 | sin29, "Abyssal Bracelets", "OA229", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa229", 0, SIN_SOUND_Armlet },
        { sinOA2 | sin30, "Verthex Bracelets", "OA230", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa230", 0, SIN_SOUND_Armlet },
        { sinOA2 | sin35, "Flaming Lady Bracelets", "OA252", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_ARMLET, "oa252", 0, SIN_SOUND_Armlet },
// sinOM1



		//Magicial Stuffs M1
		{ sinOM1 | sin01, "Pearl Beads", "OM101", ITEMSIZE * 1, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om101", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin02, "Crystal Sphere", "OM102", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om102", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin03, "Prizm Sphere", "OM103", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om103", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin04, "Bone Beads", "OM104", ITEMSIZE * 1, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om104", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin05, "Skull Beads", "OM105", ITEMSIZE * 1, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om105", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin06, "Orb", "OM106", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om106", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin07, "Holy Orb", "OM107", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om107", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin08, "Arch Orb", "OM108", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om108", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin09, "Dark Moon", "OM109", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om109", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin10, "Ceremonial Sphere", "OM110", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om110", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin11, "Orbital Beads", "OM111", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om111", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin12, "Harmony Sphere", "OM112", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om112", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin13, "Angel", "OM113", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om113", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin14, "Lucifer", "OM114", ITEMSIZE * 1, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om114", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin15, "Astral Orb", "OM115", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om115", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin16, "Rune Beads", "OM116", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om116", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin17, "Creation Orb", "OM117", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om117", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin18, "Mundane", "OM118", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om118", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin19, "Salamander Beads", "OM119", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om119", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin20, "Cosmos", "OM120", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om120", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
		{ sinOM1 | sin21, "Wyvern Orb", "OM121", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om121", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },

		//100렙제 
		{ sinOM1 | sin22, "Ebony Manes", "OM122", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om122", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },

		// pluto 제작 아이템
		{ sinOM1 | sin23, "Avernus Beads", "OM123", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om123", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },

		{ sinOM1 | sin24, "Malice Rosary", "OM124", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om124", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
        { sinOM1 | sin25, "Freyja Orb", "OM125", ITEMSIZE * 2, ITEMSIZE * 2, "Accessory", ITEM_CLASS_MAGICIAL_STUFFS, "om125", INVENTORY_POS_LHAND, SIN_SOUND_MAGICIAL },
// sinOR1


		//Ring R1
		{ sinOR1 | sin01, "Round Ring ", "OR101", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or101", 0, SIN_SOUND_RING },
		{ sinOR1 | sin02, "Round Ring #1", "OR102", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or102", 0, SIN_SOUND_RING },
		{ sinOR1 | sin03, "Round Ring #2", "OR103", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or103", 0, SIN_SOUND_RING },
		{ sinOR1 | sin04, "Round Ring #3", "OR104", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or104", 0, SIN_SOUND_RING },
		{ sinOR1 | sin05, "Gem RIng ", "OR105", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or105", 0, SIN_SOUND_RING },
		{ sinOR1 | sin06, "Gem RIng #1", "OR106", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or106", 0, SIN_SOUND_RING },
		{ sinOR1 | sin07, "Gem RIng #2", "OR107", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or107", 0, SIN_SOUND_RING },
		{ sinOR1 | sin08, "Gem RIng #3", "OR108", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or108", 0, SIN_SOUND_RING },
		{ sinOR1 | sin09, "Magic Ring ", "OR109", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or109", 0, SIN_SOUND_RING },
		{ sinOR1 | sin10, "Magic Ring #1", "OR110", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or110", 0, SIN_SOUND_RING },
		{ sinOR1 | sin11, "Magic Ring #2", "OR111", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or111", 0, SIN_SOUND_RING },
		{ sinOR1 | sin12, "Magic Ring #3", "OR112", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or112", 0, SIN_SOUND_RING },
		{ sinOR1 | sin13, "Rune Ring ", "OR113", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or113", 0, SIN_SOUND_RING },
		{ sinOR1 | sin14, "Rune Ring #1", "OR114", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or114", 0, SIN_SOUND_RING },
		{ sinOR1 | sin15, "Rune Ring #2", "OR115", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or115", 0, SIN_SOUND_RING },
		{ sinOR1 | sin16, "Rune Ring #3", "OR116", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or116", 0, SIN_SOUND_RING },
		{ sinOR1 | sin17, "Sealed Ring ", "OR117", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or117", 0, SIN_SOUND_RING },
		{ sinOR1 | sin18, "Sealed Ring #1", "OR118", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or118", 0, SIN_SOUND_RING },
		{ sinOR1 | sin19, "Sealed Ring #2", "OR119", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or119", 0, SIN_SOUND_RING },
		{ sinOR1 | sin20, "Sealed Ring #3", "OR120", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or120", 0, SIN_SOUND_RING },
		//100렙제
		{ sinOR1 | sin21, "Mystic Ring", "OR121", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or121", 0, SIN_SOUND_RING },

		{ sinOR1 | sin22, "Mystic Ring +1", "OR122", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or122", 0, SIN_SOUND_RING },
        { sinOR1 | sin23, "Mystic Ring +2", "OR123", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_RING, "or123", 0, SIN_SOUND_RING },
        { sinOR1 | sin24, "Mystic Ring +3", "OR124", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_RING, "or124", 0, SIN_SOUND_RING },
        { sinOR1 | sin25, "Guidance Ring", "OR125", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_RING, "or125", 0, SIN_SOUND_RING },
        { sinOR1 | sin26, "Guidance Ring +1", "OR126", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_RING, "or126", 0, SIN_SOUND_RING },
        { sinOR1 | sin29, "Verus Ring", "OR129", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_RING, "or129", 0, SIN_SOUND_RING },
// sinOR2



		//Ring R2
		{ sinOR2 | sin01, "G-Zone Ring", "OR201", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or201", 0, SIN_SOUND_RING },
		{ sinOR2 | sin02, "Arcane Ring", "OR202", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or202", 0, SIN_SOUND_RING },
		{ sinOR2 | sin03, "Emperor Ring", "OR203", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or203", 0, SIN_SOUND_RING },
		{ sinOR2 | sin04, "Focus Ring", "OR204", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or204", 0, SIN_SOUND_RING },

		//Ring R2
		//작성자 : 박재원,  작성일 : 08.04.07
		//내  용 : 클랜치프 링 추가
		{ sinOR2 | sin05, "Valento Ring", "OR205", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or205", 0, SIN_SOUND_RING },
		{ sinOR2 | sin06, "Zzangpy Ring", "OR206", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or206", 0, SIN_SOUND_RING },
		{ sinOR2 | sin07, "Mekhist Ring", "OR207", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or207", 0, SIN_SOUND_RING },
		{ sinOR2 | sin08, "Ede Ring", "OR208", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or208", 0, SIN_SOUND_RING },
		{ sinOR2 | sin09, "Platin Mav Ring", "OR209", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or209", 0, SIN_SOUND_RING },
		{ sinOR2 | sin10, "Grave Shakins Ring", "OR210", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or210", 0, SIN_SOUND_RING },
		{ sinOR2 | sin11, "Cyclops Ring", "OR211", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or211", 0, SIN_SOUND_RING },
		{ sinOR2 | sin12, "Bauton Ring", "OR212", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or212", 0, SIN_SOUND_RING },
		{ sinOR2 | sin13, "Guilty Gorden Ring", "OR213", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or213", 0, SIN_SOUND_RING },
		{ sinOR2 | sin14, "El Rasi Kun Ring", "OR214", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or214", 0, SIN_SOUND_RING },
		{ sinOR2 | sin15, "Fright Nemyun Ring", "OR215", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or215", 0, SIN_SOUND_RING },
		{ sinOR2 | sin16, "Apostasy Ring", "OR216", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or216", 0, SIN_SOUND_RING },
		{ sinOR2 | sin17, "Unholy Knight Ring", "OR217", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or217", 0, SIN_SOUND_RING },
		{ sinOR2 | sin18, "Vega Demir Ring", "OR218", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or218", 0, SIN_SOUND_RING },
		{ sinOR2 | sin19, "Vega Demitri Ring", "OR219", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or219", 0, SIN_SOUND_RING },
		{ sinOR2 | sin20, "Slayon Ring", "OR220", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or220", 0, SIN_SOUND_RING },
		{ sinOR2 | sin21, "Bloody Rose Ring", "OR221", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or221", 0, SIN_SOUND_RING },
		{ sinOR2 | sin22, "HellSing Ring", "OR222", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or222", 0, SIN_SOUND_RING },
		{ sinOR2 | sin23, "Vermun Actarun Ring", "OR223", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or223", 0, SIN_SOUND_RING },
		{ sinOR2 | sin24, "STYX Archon Ring", "OR224", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or224", 0, SIN_SOUND_RING },
		{ sinOR2 | sin25, "RaShas Ring", "OR225", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or225", 0, SIN_SOUND_RING },

		// 박재원 - 산타 링 추가
		{ sinOR2 | sin27, "Santa Ring", "OR227", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or227", 0, SIN_SOUND_RING },
		// 박재원 - 이벤트 링 추가(7일)
		{ sinOR2 | sin28, "Event Ring", "OR228", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or228", 0, SIN_SOUND_RING },
		// 박재원 - 이벤트 링 추가(1시간)
		{ sinOR2 | sin29, "Event Ring(1 Hour)", "OR229", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or228", 0, SIN_SOUND_RING },
		// 박재원 - 이벤트 링 추가(1일)
		{ sinOR2 | sin30, "Event Ring(1 Day)", "OR230", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or228", 0, SIN_SOUND_RING },
		// 박재원 - 보스 몬스터 링 추가
		{ sinOR2 | sin31, "Babel Ring", "OR231", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or231", 0, SIN_SOUND_RING },
		{ sinOR2 | sin32, "Fury Ring", "OR232", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or232", 0, SIN_SOUND_RING },
		// 장별 - 하트링 추가
		{ sinOR2 | sin33, "Heart Ring(7 Days)", "OR233", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or233", 0, SIN_SOUND_RING },
		//장별 - 복날 이벤트 링 추가
		{ sinOR2 | sin34, "Fried Chicken Ring", "OR234", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or234", 0, SIN_SOUND_RING },
		{ sinOR2 | sin35, "Spicy Chicken Ring", "OR235", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or235", 0, SIN_SOUND_RING },
		// 장별 - 소울스톤 링 추가
		{ sinOR2 | sin36, "Decoy Ring", "OR236", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or236", 0, SIN_SOUND_RING },
		{ sinOR2 | sin37, "Titan Ring", "OR237", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or237", 0, SIN_SOUND_RING },
		{ sinOR2 | sin38, "Witch Ring", "OR238", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or238", 0, SIN_SOUND_RING },
		{ sinOR2 | sin39, "Sadness Ring", "OR239", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or239", 0, SIN_SOUND_RING },
		{ sinOR2 | sin40, "Gulgar Ring", "OR240", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or240", 0, SIN_SOUND_RING },

		//유니크
		{ sinOR2 | sin05, "Valento Ring", "OR205", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_RING, "or205", 0, SIN_SOUND_RING },
        { sinOR2 | sin48, "Shy Ring", "OR248", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_RING, "or248", 0, SIN_SOUND_RING },
// sinOS1


		//Sheltom S1  
		{ sinOS1 | sin01, "Lucidy", "OS101", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os101", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin02, "Sereno", "OS102", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os102", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin03, "Fadeo", "OS103", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os103", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin04, "Sparky", "OS104", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os104", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin05, "Raident", "OS105", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os105", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin06, "Transparo", "OS106", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os106", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin07, "Murky", "OS107", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os107", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin08, "Devine", "OS108", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os108", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin09, "Celesto", "OS109", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os109", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin10, "Mirage", "OS110", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os110", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin11, "Inferna", "OS111", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os111", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin12, "Enigma", "OS112", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os112", 0, SIN_SOUND_SHELTOM },
		//100렙제 
		{ sinOS1 | sin13, "Bellum", "OS113", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os113", 0, SIN_SOUND_SHELTOM },
		// 박재원 - 오르도 쉘텀 추가(에이징 19, 20차때 사용)
		{ sinOS1 | sin14, "Ordo", "OS114", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os114", 0, SIN_SOUND_SHELTOM },

		// 박재원 - 매직 쉘텀 14종 추가(매직 포스 제작용) 매직 포스 추가
		{ sinOS1 | sin21, "Magic Lucidy", "OS121", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os101", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin22, "Magic Sereno", "OS122", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os102", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin23, "Magic Fadeo", "OS123", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os103", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin24, "Magic Sparky", "OS124", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os104", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin25, "Magic Raident", "OS125", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os105", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin26, "Magic Transparo", "OS126", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os106", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin27, "Magic Murky", "OS127", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os107", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin28, "Magic Devine", "OS128", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os108", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin29, "Magic Celesto", "OS129", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os109", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin30, "Magic Mirage", "OS130", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os110", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin31, "Magic Inferna", "OS131", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os111", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin32, "Magic Enigma", "OS132", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os112", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin33, "Magic Bellum", "OS133", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os113", 0, SIN_SOUND_SHELTOM },
		{ sinOS1 | sin34, "Magic Ordo", "OS134", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_SHELTOM, "os114", 0, SIN_SOUND_SHELTOM },

        { sinOS1 | sin15, "Gemma", "OS115", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_SHELTOM, "os115", 0, SIN_SOUND_SHELTOM },
        { sinOS1 | sin16, "Purus", "OS116", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_SHELTOM, "os116", 0, SIN_SOUND_SHELTOM },
        { sinOS1 | sin17, "Veritas", "OS117", ITEMSIZE, ITEMSIZE, "Accessory", ITEM_CLASS_SHELTOM, "os117", 0, SIN_SOUND_SHELTOM },
};
}

ItemCategory Accessories() noexcept
{
    return {entries, std::size(entries)};
}
}
