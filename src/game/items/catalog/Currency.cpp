#include "Currency.h"
#include <iterator>

namespace Priston::Items
{
namespace
{
const sITEM entries[] = {

// sinGG1


		//돈 젤루 마지막에 넣어야한다 (왜인지는 기억이 안나네 ........)
		{sinGG1|sin01  ,"Gold"  ,"GG101",  ITEMSIZE*1, ITEMSIZE*1,"Gold",  0   ,"DRCOIN" , 0 ,SIN_SOUND_COIN}, 
		{sinGG1|sin02  ,"Exp"   ,"GG102",  ITEMSIZE*1, ITEMSIZE*1,"Exp" ,  0   ,"DRExp" , 0  ,SIN_SOUND_MAGICIAL}, 

};
}

ItemCategory Currency() noexcept
{
    return {entries, std::size(entries)};
}
}
