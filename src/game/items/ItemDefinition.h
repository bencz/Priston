#pragma once

#include <cstddef>
#include <cstdint>

namespace Priston::Items
{
// Immutable catalogue metadata, not the live inventory state or a wire format.
// Field order mirrors the initialized prefix of sITEM.
struct ItemDefinition
{
    std::uint32_t code;
    char name[32];
    char category[16];
    int width;
    int height;
    char directory[64];
    std::uint32_t itemClass;
    char dropModel[64];
    std::uint32_t equipPosition;
    int sound;
    int weaponClass = 0;
};

struct CatalogView
{
    const ItemDefinition* entries;
    std::size_t count;
};
}
