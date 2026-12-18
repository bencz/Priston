#include "Armors.h"
#include <iterator>

namespace Priston::Items
{
namespace
{
const sITEM entries[] = {

// sinDA1


		/*------------------------*
		*	방어구  (Amor ,Boots .. )
		*-------------------------*/

		//갑옷
		{ sinDA1 | sin01, "Nude", "DA101", ITEMSIZE * 0, ITEMSIZE * 0, "Defense", ITEM_CLASS_ARMOR, "da101", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR }, //Nude
		{ sinDA1 | sin02, "Battle Suit", "DA102", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da102", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin03, "Leather Armor", "DA103", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da103", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin04, "Brigandine", "DA104", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da104", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin05, "Steel Armor", "DA105", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da105", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin06, "Round Armor", "DA106", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da106", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin07, "Breast Plate Armor", "DA107", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da107", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin08, "Ring Armor", "DA108", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da108", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin09, "Scale Armor", "DA109", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da109", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin10, "Synthethic Armor", "DA110", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da110", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin11, "Full Plate Armor", "DA111", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da111", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin12, "Full Metal Armor", "DA112", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da112", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin13, "Supreme Armor", "DA113", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da113", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin14, "Spiked Armor", "DA114", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da114", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin15, "Titan Armor", "DA115", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da115", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin16, "Extreme Armor", "DA116", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da116", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin17, "Ancient Armor", "DA117", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da117", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin18, "Minotaur Armor", "DA118", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da118", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin19, "Doom Armor", "DA119", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da119", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin20, "Salamander Armor", "DA120", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da120", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin21, "Wyvern Armor", "DA121", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da121", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin22, "Dragon Armor", "DA122", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da122", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		//100렙제 
		{ sinDA1 | sin23, "PhoeniX Armor", "DA123", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da123", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },

		// pluto 제작 아이템
		{ sinDA1 | sin24, "Frenzy Armor", "DA124", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da124", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },

		{ sinDA1 | sin25, "HighLander Armor", "DA125", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da125", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin26, "Magic Armor", "DA126", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da126", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin27, "Cronus Armor", "DA127", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da127", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin28, "Mythology Armor", "DA128", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da128", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin29, "Deadly Armor", "DA129", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da129", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin30, "Flame Armor", "DA301", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da301", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin56, "Verus Armor", "DA302", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da302", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin57, "Abyssal Armor", "DA303", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da303", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin58, "Verthex Armor", "DA304", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da304", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		//========
		{ sinDA1 | sin31, "Party Costume(7Day)", "DA131", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da131", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin32, "Party Costume(30Day)", "DA132", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da132", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin33, "Party Costume(7Day)", "DA133", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da133", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin34, "Party Costume(30Day)", "DA134", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da134", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },

		{ sinDA1 | sin35, "Idas Armor(7Day)", "DA135", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da135", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin36, "Idas Armor(30Day)", "DA136", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da136", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin37, "Idas Armor(7Day)", "DA137", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da137", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin38, "Idas Armor(30Day)", "DA138", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da138", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },

		{ sinDA1 | sin39, "Silver Party Costume(7Day)", "DA139", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da139", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin40, "Silver Party Costume(30Day)", "DA140", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da140", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin41, "Silver Party Costume(7Day)", "DA141", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da141", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin42, "Silver Party Costume(30Day)", "DA142", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da142", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },

		{ sinDA1 | sin43, "Taless Armor(7Day)", "DA143", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da143", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin44, "Taless Armor(30Day)", "DA144", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da144", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin45, "Taless Armor(7Day)", "DA145", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da145", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin46, "Taless Armor(30Day)", "DA146", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da146", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },

		//======================================== 월드컵 응원복 060602 성근 ===============================================================================
		{ sinDA1 | sin47, "Korea replica", "DA147", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da147", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },

		// pluto 설날 이벤트 한복
		{ sinDA1 | sin48, "Korean dress", "DA148", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da148", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },

		//일본전용
		{ sinDA1 | sin49, "Gaia Armor", "DA149", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da149", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },

		{ sinDA1 | sin50, "Iris Armor", "DA150", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da150", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },

		// 장별 - 대장장이의 혼
		{ sinDA1 | sin51, "Black Gaia Armor", "DA151", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da151", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },

		{ sinDA1 | sin52, "Black Iris Armor", "DA152", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da152", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },

		// 박재원 - 수영복 복장 추가
		{ sinDA1 | sin54, "Beach Costume(30Day)", "DA154", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da154", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
		{ sinDA1 | sin55, "Beach Costume(30Day)", "DA155", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da155", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },

};
}

ItemCategory Armors() noexcept
{
    return {entries, std::size(entries)};
}
}
