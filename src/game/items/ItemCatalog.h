#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

struct sITEM;

namespace Priston::Items
{
// Fills a fresh, zero-initialized array; never call on live inventory/catalogue
// entries holding surfaces. Insufficient capacity or occupied CODE slots are
// rejected before any write. The unused destination tail remains untouched.
bool BuildItemCatalog(sITEM* destination, std::size_t capacity) noexcept;
std::size_t ItemCatalogCount() noexcept;
int FindItemIndex(std::uint32_t code) noexcept;
int FindItemIndex(std::string_view category) noexcept;
}
