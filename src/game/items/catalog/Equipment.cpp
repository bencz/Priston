#include "Equipment.h"
#include <iterator>

namespace Priston::Items
{
namespace
{
const sITEM entries[] = {

// sinDB1


		//Boots B1
		{ sinDB1 | sin01, "Leather Boots", "DB101", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db101", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin02, "Elven Boots", "DB102", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db102", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin03, "Steel Boots", "DB103", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db103", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin04, "Long Boots", "DB104", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db104", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin05, "Chain Boots", "DB105", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db105", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin06, "Plated Boots", "DB106", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db106", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin07, "Brass Boots", "DB107", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db107", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin08, "War Boots", "DB108", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db108", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin09, "Metal Boots", "DB109", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db109", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin10, "Chaos Boots", "DB110", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db110", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin11, "Holy Boots", "DB111", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db111", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin12, "Spiked Boots", "DB112", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db112", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin13, "Grand Boots", "DB113", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db113", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin14, "Winged Boots", "DB114", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db114", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin15, "Titan Boots", "DB115", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db115", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin16, "Saint Boots", "DB116", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db116", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin17, "Wyvern Boots", "DB117", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db117", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin18, "Rune Boots", "DB118", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db118", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin19, "Royal Boots", "DB119", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db119", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin20, "Dragon Boots", "DB120", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db120", 0, SIN_SOUND_BOOTS },
		//100렙제
		{ sinDB1 | sin21, "Inferno Boots", "DB121", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db121", 0, SIN_SOUND_BOOTS },

		// pluto 제작 아이템
		{ sinDB1 | sin22, "Phoenix Boots", "DB122", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db122", 0, SIN_SOUND_BOOTS },

		{ sinDB1 | sin23, "Frenzy Boots", "DB123", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db123", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin24, "Cronus Boots", "DB124", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db124", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin25, "Mythology Boots", "DB125", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db125", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin26, "Deadly Boots", "DB126", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db126", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin27, "Flame Boots", "DB127", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db127", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin28, "Verus Boots", "DB128", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db128", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin29, "Abyssal Boots", "DB129", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db129", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin44, "Verthex Boots", "DB144", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db144", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin50, "Draxos Boots", "DB150", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db150", 0, SIN_SOUND_BOOTS },

		//유니크 부츠 
		{ sinDB1 | sin30, "Mokova Boots ", "DB130", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db130", 0, SIN_SOUND_BOOTS },
		// 박재원 - 스피드부츠 아이템(7일, 30일)
		{ sinDB1 | sin31, "Speed Boots(7Days)", "DB131", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db131", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin32, "Speed Boots(30Days)", "DB132", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db132", 0, SIN_SOUND_BOOTS },
		// 장별 - 스피드 부츠(1일)
		{ sinDB1 | sin33, "Speed Boots(1 Day)", "DB133", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db133", 0, SIN_SOUND_BOOTS },
		{ sinDB1 | sin34, "Speed Boots(1H)", "DB134", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_BOOTS, "db134", 0, SIN_SOUND_BOOTS },
// sinDG1


		//Gloves G1
		{ sinDG1 | sin01, "Leather Gloves", "DG101", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg101", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin02, "Leather Half Gauntlets", "DG102", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg102", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin03, "Steel Half Gauntlets", "DG103", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg103", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin04, "Clamshell Gauntlets", "DG104", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg104", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin05, "Finger Gauntlets", "DG105", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg105", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin06, "Gothic Mitten Gauntlets", "DG106", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg106", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin07, "War Gauntlets", "DG107", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg107", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin08, "Metal Gauntlets", "DG108", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg108", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin09, "Holy Gauntlets", "DG109", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg109", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin10, "Great Gauntlets", "DG110", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg110", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin11, "Brass Gauntlets", "DG111", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg111", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin12, "Giant Gauntlets", "DG112", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg112", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin13, "Titan Gauntlets", "DG113", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg113", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin14, "Grand Gauntlets", "DG114", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg114", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin15, "Ivory Gauntlets", "DG115", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg115", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin16, "Saint Gauntlets", "DG116", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg116", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin17, "Diamond Gauntlets", "DG117", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg117", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin18, "Angel Gauntlets", "DG118", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg118", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin19, "Relic Gauntlets", "DG119", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg119", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin20, "Dragon Gauntlets", "DG120", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg120", 0, SIN_SOUND_GLOVES },
		//100렙제
		{ sinDG1 | sin21, "INferno Gauntlets", "DG121", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg121", 0, SIN_SOUND_GLOVES },

		// pluto 제작 아이템
		{ sinDG1 | sin22, "Phoenix Gauntlets", "DG122", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg122", 0, SIN_SOUND_GLOVES },

		{ sinDG1 | sin23, "Frenzy Gauntlets", "DG123", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg123", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin24, "Cronus Gauntlets", "DG124", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg124", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin25, "Mythology Gauntlets", "DG125", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg125", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin26, "Deadly Gauntlets", "DG126", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg126", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin27, "Flame Gauntlets", "DG127", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg127", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin28, "Verus Gauntlets", "DG128", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg128", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin29, "Abyssal Gauntlets", "DG129", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg129", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin31, "Verthex Gauntlets", "DG131", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg131", 0, SIN_SOUND_GLOVES },
		{ sinDG1 | sin30, "Greedy Gauntlets", "DG130", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_GLOVES, "dg130", 0, SIN_SOUND_GLOVES },
// sinDS1


		//Shields S1 //현재 방패 드롭아이템을 고쳤다 음하하하 
		{ sinDS1 | sin01, "Wood Shield", "DS101", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_SHIELDS, "ds101", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin02, "Targe", "DS102", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_SHIELDS, "ds102", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin03, "Steel Buckler", "DS103", ITEMSIZE * 2, ITEMSIZE * 2, "Defense", ITEM_CLASS_SHIELDS, "ds103", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin04, "Kite Shield", "DS104", ITEMSIZE * 2, ITEMSIZE * 3, "Defense", ITEM_CLASS_SHIELDS, "ds104", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin05, "Tower Shield", "DS105", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds105", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin06, "Metalic Shield", "DS106", ITEMSIZE * 2, ITEMSIZE * 3, "Defense", ITEM_CLASS_SHIELDS, "ds106", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin07, "Scutum", "DS107", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds107", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin08, "Great Shield", "DS108", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds108", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin09, "Brass Shield", "DS109", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds109", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin10, "Claw Shield", "DS110", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds110", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin11, "Winged Shield", "DS111", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds111", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin12, "Spiked Shield", "DS112", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds112", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin13, "Grand Shield", "DS113", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds113", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin14, "Titan Shield", "DS114", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds114", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin15, "Gladiator Shield", "DS115", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds115", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin16, "Fury Shield", "DS116", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds116", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin17, "Titan Shield", "DS117", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds117", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin18, "Mystic Shield", "DS118", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds118", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin19, "Vampire Shield", "DS119", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds119", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin20, "Dragon Shield", "DS120", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds120", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		//100렙제 
		{ sinDS1 | sin21, "Phoenix Shield", "DS121", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds121", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },

		// pluto 제작 아이템
		{ sinDS1 | sin22, "Dreadnaught Shield", "DS122", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds122", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },

		{ sinDS1 | sin23, "Inferno Shield", "DS123", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds123", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin24, "Cronus Shield", "DS124", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds124", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin25, "Mythology Shield", "DS125", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds125", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin26, "Deadly Shield", "DS126", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds126", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin27, "Flame Shield", "DS127", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds127", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin28, "Verus Shield", "DS128", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds128", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin55, "Abyssal Shield", "DS155", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds155", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },
		{ sinDS1 | sin29, "Verthex Shield", "DS129", ITEMSIZE * 2, ITEMSIZE * 4, "Defense", ITEM_CLASS_SHIELDS, "ds129", INVENTORY_POS_LHAND, SIN_SOUND_SHIELDS },

};
}

ItemCategory Equipment() noexcept
{
    return {entries, std::size(entries)};
}
}
