#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "game/items/ItemTable.h"
#include "WikiMagicWeaponsFixtures.h"
#include "WikiMeleeWeaponsFixtures.h"
#include "WikiRangedWeaponsFixtures.h"

#include <array>
#include <cstring>
#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
void Require(bool condition, const std::string& message)
{
    if (!condition) throw std::runtime_error(message);
}

const sITEM& Entry(DWORD code)
{
    for (int i = 0; i < MAX_ITEM; ++i)
        if (sItem[i].CODE == code) return sItem[i];
    throw std::runtime_error("Handedness fixture is missing from the item table");
}

// These two helpers touch only the primary inventory, equip-slot descriptors
// and AutoSetItemIndex. Preserve those globals even if an assertion throws.
struct SavedInventory
{
    std::array<sITEM, INVENTORY_MAXITEM> items;
    std::array<sINVENTORY, INVENTORY_MAX_POS> slots;
    int autoSetIndex;

    SavedInventory() : autoSetIndex(AutoSetItemIndex)
    {
        std::memcpy(items.data(), cInvenTory.InvenItem, sizeof(cInvenTory.InvenItem));
        std::memcpy(slots.data(), sInven, sizeof(sInven));
    }
    ~SavedInventory()
    {
        std::memcpy(cInvenTory.InvenItem, items.data(), sizeof(cInvenTory.InvenItem));
        std::memcpy(sInven, slots.data(), sizeof(sInven));
        AutoSetItemIndex = autoSetIndex;
    }
};

void ResetInventory()
{
    std::memset(cInvenTory.InvenItem, 0, sizeof(cInvenTory.InvenItem));
    std::memset(sInven, 0, sizeof(sInven));
    sInven[0].Position = INVENTORY_POS_RHAND;
    sInven[0].Rect = {20, 30, 86, 140};
    sInven[1].Position = INVENTORY_POS_LHAND;
    sInven[1].Rect = {120, 30, 186, 140};
    AutoSetItemIndex = 0;
}

void CheckWeapon(DWORD code, const char* category, bool expectedTwoHand)
{
    const std::string label = category;
    const auto& catalogue = Entry(code);
    Require(std::strcmp(catalogue.LastCategory, category) == 0,
        label + ": wrong catalogue identity");
    Require(catalogue.Class == (expectedTwoHand ? ITEM_CLASS_WEAPON_TWO : ITEM_CLASS_WEAPON_ONE),
        label + ": wrong one/two-hand classification");

    ResetInventory();
    auto& weapon = cInvenTory.InvenItem[0];
    weapon = catalogue;
    weapon.Flag = 1;
    weapon.ItemPosition = 2;
    weapon.x = 141;
    weapon.y = 51;
    weapon.sItemInfo.CODE = code;
    weapon.sItemInfo.Price = 12345;
    weapon.lpItem = nullptr;
    weapon.lpTempItem = nullptr;
    sInven[0].ItemIndex = 1;
    const auto before = weapon;
    Require(cInvenTory.SetTwoHandItem(&weapon) != 0, label + ": SetTwoHandItem failed");
    Require(weapon.SetModelPosi == before.SetModelPosi,
        label + ": inventory normalization changed the model attachment");
    if ((code & sinITEM_MASK2) == sinWS1)
        Require(weapon.SetModelPosi == INVENTORY_POS_LHAND,
            label + ": bow lost its left-hand model attachment");

    if (expectedTwoHand)
    {
        Require(weapon.ItemPosition == 1 && sInven[0].ItemIndex == 1 && sInven[1].ItemIndex == 2,
            label + ": two-hand normalization/phantom slot differs");
        Require(weapon.x == 20 + (66 - weapon.w) / 2 && weapon.y == 30 + (110 - weapon.h) / 2,
            label + ": real weapon was not centered in the right-hand slot");
        const auto& phantom = cInvenTory.InvenItem[1];
        Require(phantom.Flag == 1 && phantom.ItemPosition == 2 && phantom.Class == ITEM_CLASS_WEAPON_TWO &&
            phantom.CODE == 0 && phantom.sItemInfo.CODE == code && phantom.sItemInfo.Price == 12345 &&
            phantom.w == weapon.w && phantom.h == weapon.h && phantom.lpItem == weapon.lpItem,
            label + ": left-hand phantom contents differ");
        Require(phantom.x == 120 + (66 - weapon.w) / 2 && phantom.y == 30 + (110 - weapon.h) / 2,
            label + ": phantom was not centered in the left-hand slot");
    }
    else
    {
        Require(std::memcmp(&weapon, &before, sizeof(weapon)) == 0 && sInven[1].ItemIndex == 0,
            label + ": one-hand weapon was normalized or created a phantom");
    }
    for (int i = expectedTwoHand ? 2 : 1; i < INVENTORY_MAXITEM; ++i)
        Require(cInvenTory.InvenItem[i].Flag == 0, label + ": unexpected extra inventory entry");

    // OverlapTwoHandItem only selects an index for its caller to move later.
    // Test both insertion positions with a real one-hand weapon and shield;
    // do not call the equipment-clearing or stat/model-update paths.
    ResetInventory();
    cInvenTory.InvenItem[0] = Entry(sinWM1 | sin26);
    cInvenTory.InvenItem[0].Flag = 1;
    cInvenTory.InvenItem[0].ItemPosition = 1;
    cInvenTory.InvenItem[1] = Entry(sinDS1 | sin01);
    cInvenTory.InvenItem[1].Flag = 1;
    cInvenTory.InvenItem[1].ItemPosition = 2;
    sInven[0].ItemIndex = 1;
    sInven[1].ItemIndex = 2;
    auto occupied = std::make_unique<SavedInventory>();
    auto incoming = catalogue;
    for (int position : {1, 2})
    {
        incoming.ItemPosition = position;
        AutoSetItemIndex = 99;
        Require(cInvenTory.OverlapTwoHandItem(&incoming) != 0,
            label + ": overlap selection failed");
        Require(AutoSetItemIndex == (expectedTwoHand ? (position == 1 ? 2 : 1) : 0),
            label + ": wrong occupied hand selected for displacement");
        Require(std::memcmp(cInvenTory.InvenItem, occupied->items.data(), sizeof(cInvenTory.InvenItem)) == 0 &&
            std::memcmp(sInven, occupied->slots.data(), sizeof(sInven)) == 0,
            label + ": overlap selection moved or changed an occupied item");
        Require(incoming.SetModelPosi == catalogue.SetModelPosi,
            label + ": overlap selection changed the model attachment");
    }
}
}

int RunWeaponHandednessTests()
{
    Require(Priston::Items::InitializeItemTable(), "Handedness item-table initialization failed");
    auto saved = std::make_unique<SavedInventory>();
    static_assert(std::size(WikiMeleeWeaponsFixtures::Added) + std::size(WikiMagicWeaponsFixtures::Added) +
        std::size(WikiRangedWeaponsFixtures::Added) == 56);
    for (const auto& item : WikiMeleeWeaponsFixtures::Added)
        CheckWeapon(item.code, item.category, true);
    for (const auto& item : WikiMagicWeaponsFixtures::Added)
        CheckWeapon(item.code, item.category, true);
    for (const auto& item : WikiRangedWeaponsFixtures::Added)
        CheckWeapon(item.code, item.category, (item.code & sinITEM_MASK2) == sinWS1);
    CheckWeapon(sinWM1 | sin26, "WM126", false);
    std::cout << "56 added weapons and the one-hand WM126 control passed inventory handedness/overlap checks.\n";
    return 0;
}
