#include "game/items/amulets/amulets.h"
#include "render/bridge/GameRenderDevice.h"
#include "game/items/sinItem.h"

namespace Priston::Items
{
namespace
{
// code, name, category, width, height, directory, class,
// drop model, equip position, sound, optional weapon class
constexpr ItemDefinition entries[] = {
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
    {sinOA1|sin21  ,"Mystic Amulet",     "OA121",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa121" ,0,SIN_SOUND_AMULET},
    {sinOA1|sin22  ,"Mystic Amulet +1",  "OA122",  ITEMSIZE*1, ITEMSIZE*1,"Accessory",ITEM_CLASS_AMULET,"oa122" ,0,SIN_SOUND_AMULET},
    { sinOA1 | sin30, "켈베쥬 아뮬렛", "OA130", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa130", 0, SIN_SOUND_AMULET },
    { sinOA1 | sin32, "Santa Amulet", "OA132", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa132", 0, SIN_SOUND_AMULET },
    { sinOA1 | sin33, "Event Amulet", "OA133", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa133", 0, SIN_SOUND_AMULET },
    { sinOA1 | sin34, "Event Amulet(1시간)", "OA134", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa133", 0, SIN_SOUND_AMULET },
    { sinOA1 | sin35, "Event Amulet(1일)", "OA135", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa133", 0, SIN_SOUND_AMULET },
    { sinOA1 | sin36, "Snowflower Amulet(7일)", "OA136", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa136", 0, SIN_SOUND_AMULET },
    { sinOA1 | sin37, "하트아뮬렛(7일)", "OA137", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa137", 0, SIN_SOUND_AMULET },
    { sinOA1 | sin38, "삼계탕 아뮬렛", "OA138", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa138", 0, SIN_SOUND_AMULET },
    { sinOA1 | sin39, "머핀 아뮬렛", "OA139", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa139", 0, SIN_SOUND_AMULET },
    { sinOA1 | sin40, "슬리버 아뮬렛", "OA140", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa140", 0, SIN_SOUND_AMULET },
    { sinOA1 | sin41, "메트론 아뮬렛", "OA141", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa141", 0, SIN_SOUND_AMULET },
    { sinOA1 | sin42, "그로테스크 아뮬렛", "OA142", ITEMSIZE * 1, ITEMSIZE * 1, "Accessory", ITEM_CLASS_AMULET, "oa142", 0, SIN_SOUND_AMULET },
};
}

CatalogView GetAmulets() noexcept
{
    return {entries, sizeof(entries) / sizeof(entries[0])};
}
}
