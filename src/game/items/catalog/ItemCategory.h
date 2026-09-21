#pragma once

#include "game/items/ItemTypes.h"
#include <cstddef>

namespace Priston::Items
{
// Borrowed immutable entries owned by a category translation unit. The item
// records use the existing sITEM aggregate; this is not another item schema.
struct ItemCategory
{
    const sITEM* data;
    std::size_t count;
};
}
