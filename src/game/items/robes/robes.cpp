#include "game/items/robes/robes.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
    { sinDA2 | sin01, "Nude", "DA201", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da202", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR }, //Nude
    { sinDA2 | sin02, "Faded Robe", "DA202", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da202", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin03, "Enhanced Robe", "DA203", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da203", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin04, "Battle Robe", "DA204", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da204", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin05, "Elven Robe", "DA205", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da205", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin06, "Dryad Robe", "DA206", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da206", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin07, "Nymph Robe", "DA207", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da207", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin08, "Apperntice Robe", "DA208", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da208", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin09, "Disciple Robe", "DA209", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da209", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin10, "Master Robe", "DA210", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da210", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin11, "Arch Robe", "DA211", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da211", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin12, "Saint Robe", "DA212", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da212", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin13, "Royal Robe", "DA213", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da213", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin14, "Mystic Robe", "DA214", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da214", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin15, "Devine Robe", "DA215", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da215", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin16, "Bishop", "DA216", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da216", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin17, "Celestial Robe", "DA217", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da217", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin18, "Salvation Robe", "DA218", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da218", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin19, "Alchemist Robe", "DA219", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da219", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin20, "Astral Robe", "DA220", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da220", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin21, "Archon Robe", "DA221", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da221", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin22, "Angel Robe", "DA222", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da222", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin23, "Ruah Robe", "DA223", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da223", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin24, "Eternal Robe", "DA224", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da224", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin25, "Archangel Robe", "DA225", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da225", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin31, "파티 코스튬(7일)", "DA231", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da231", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin32, "파티 코스튬(30일)", "DA232", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da232", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin33, "파티 코스튬(7일)", "DA233", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da233", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin34, "파티 코스튬(30일)", "DA234", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da234", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin35, "마르다노스 로브(7일)", "DA235", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da235", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin36, "마르다노스 로브(30일)", "DA236", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da236", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin37, "마르다노스 로브(7일)", "DA237", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da237", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin38, "마르다노스 로브(30일)", "DA238", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da238", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin39, "실버 파티 코스튬(7일)", "DA239", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da239", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin40, "실버 파티 코스튬(30일)", "DA240", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da240", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin41, "실버 파티 코스튬(7일)", "DA241", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da241", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin42, "실버 파티 코스튬(30일)", "DA242", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da242", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin43, "미갈 로브(7일)", "DA243", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da243", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin44, "미갈 로브(30일)", "DA244", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da244", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin45, "미갈 로브(7일)", "DA245", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da245", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin46, "미갈 로브(30일)", "DA246", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da246", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin47, "레리카 로브", "DA247", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da247", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin48, "한복 로브", "DA248", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da248", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin49, "가이아 로브", "DA249", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da249", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin50, "이리스 로브", "DA250", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da250", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin51, "블랙 가이아 로브", "DA251", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da251", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin52, "블랙 이리스 로브", "DA252", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da252", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin54, "남자 수영복(30일)", "DA254", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da254", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
    { sinDA2 | sin55, "여자 수영복(30일)", "DA255", ITEMSIZE * 3, ITEMSIZE * 4, "Defense", ITEM_CLASS_ARMOR, "da255", INVENTORY_POS_ARMOR, SIN_SOUND_ARMOR },
};
}

CatalogView GetRobes() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
