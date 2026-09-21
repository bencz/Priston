#include "game/items/currency/currency.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
    {sinGG1|sin01  ,"Gold"  ,"GG101",  ITEMSIZE*1, ITEMSIZE*1,"Gold",  0   ,"DRCOIN" , 0 ,SIN_SOUND_COIN},
    {sinGG1|sin02  ,"Exp"   ,"GG102",  ITEMSIZE*1, ITEMSIZE*1,"Exp" ,  0   ,"DRExp" , 0  ,SIN_SOUND_MAGICIAL},
};
}

CatalogView GetCurrency() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
