#include "game/items/armors/armors.h"
#include "game/items/armors/ArmorAppearance.h"
#include <cstdio>
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"
#include "game/items/ItemCode.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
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
    { sinDA1 | sin23, "PhoeniX Armor", "DA123", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da123", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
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
    { sinDA1 | sin31, "파티 코스튬(7일)", "DA131", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da131", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin32, "파티 코스튬(30일)", "DA132", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da132", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin33, "파티 코스튬(7일)", "DA133", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da133", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin34, "파티 코스튬(30일)", "DA134", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da134", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin35, "이다스 아머(7일)", "DA135", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da135", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin36, "이다스 아머(30일)", "DA136", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da136", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin37, "이다스 아머(7일)", "DA137", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da137", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin38, "이다스 아머(30일)", "DA138", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da138", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin39, "실버 파티 코스튬(7일)", "DA139", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da139", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin40, "실버 파티 코스튬(30일)", "DA140", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da140", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin41, "실버 파티 코스튬(7일)", "DA141", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da141", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin42, "실버 파티 코스튬(30일)", "DA142", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da142", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin43, "탈레스 아머(7일)", "DA143", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da143", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin44, "탈레스 아머(30일)", "DA144", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da144", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin45, "탈레스 아머(7일)", "DA145", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da145", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin46, "탈레스 아머(30일)", "DA146", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da146", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin47, "레플리카 갑옷", "DA147", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da147", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin48, "한복 갑옷", "DA148", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da148", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin49, "가이아 아머", "DA149", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da149", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin50, "이리스 아머", "DA150", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da150", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin51, "블랙 가이아 아머", "DA151", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da151", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin52, "블랙 이리스 아머", "DA152", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da152", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin54, "남자 수영복(30일)", "DA154", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da154", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA1 | sin55, "여자 수영복(30일)", "DA155", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da155", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
};
}

CatalogView GetArmors() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}

ArmorAppearance ResolveArmorAppearance(std::uint32_t code) noexcept
{
    switch (code)
    {
    case sinDA1 | sin26: return {0, 25};
    case sinDA1 | sin27: return {0, 26};
    case sinDA1 | sin28: return {0, 27};
    case sinDA1 | sin29: return {0, 28};
    case sinDA1 | sin30: return {0, 29};
    case sinDA1 | sin56: return {0, 30};
    case sinDA1 | sin57: return {0, 31};
    case sinDA1 | sin58: return {0, 32};
    default: break;
    }
    const auto family = code & sinITEM_MASK2;
    if (family != sinDA1 && family != sinDA2) return {};
    const int ordinal = static_cast<int>((code & sinITEM_MASK3) >> 8);
    return {ordinal > 25 ? ordinal - 17 : ordinal, 0};
}

bool FormatArmorAsset(ArmorAppearance appearance, int jobCode, char* output,
    unsigned capacity) noexcept
{
    // Numeric actor JOB_CODE, not the specialization bit mask. Slot zero is
    // deliberately invalid; callers validate the actor before requesting a path.
    constexpr const char* prefixes[] = {"", "B", "A", "D", "C", "mB", "mA", "mD", "mC"};
    if (!output || capacity == 0) return false;
    output[0] = '\0';
    if (jobCode < 1 || jobCode > 8 || appearance.assetNumber < 25 ||
        appearance.assetNumber > 32) return false;
    const int length = std::snprintf(output, capacity, "%s%03d.ini",
        prefixes[jobCode], appearance.assetNumber);
    if (length < 0 || static_cast<unsigned>(length) >= capacity)
    {
        output[0] = '\0';
        return false;
    }
    return true;
}
}
