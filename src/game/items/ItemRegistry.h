#pragma once

#include "game/items/ItemDefinition.h"

#include <array>
#include <cstring>
#include <limits>
#include <string_view>

namespace Priston::Items
{
// Non-owning, allocation-free index of immutable definitions. The input arrays
// must outlive the registry. Build once, then share only const access.
template<std::size_t Capacity>
class ItemRegistry
{
    static_assert(Capacity > 0 && Capacity <= std::numeric_limits<std::int16_t>::max(),
        "Catalogue indices must fit the signed 16-bit actor equipment protocol");
    static constexpr std::size_t BucketCount = [] {
        std::size_t size = 1;
        while (size < Capacity * 2) size *= 2;
        return size;
    }();
    using Buckets = std::array<std::uint16_t, BucketCount>;
    std::array<const ItemDefinition*, Capacity> definitions_{};
    Buckets codes_{};
    Buckets categories_{};
    std::size_t count_ = 0;

    static unsigned char Fold(unsigned char value) noexcept
    {
        return value >= 'A' && value <= 'Z' ? value + ('a' - 'A') : value;
    }
    static std::uint32_t HashCode(std::uint32_t value) noexcept
    {
        value ^= value >> 16;
        value *= 0x7feb352du;
        value ^= value >> 15;
        value *= 0x846ca68bu;
        return value ^ (value >> 16);
    }
    static std::uint32_t HashCategory(std::string_view value) noexcept
    {
        std::uint32_t hash = 2166136261u;
        for (unsigned char c : value) hash = (hash ^ Fold(c)) * 16777619u;
        return hash;
    }
    static bool EqualCategory(std::string_view query, const char* category) noexcept
    {
        std::size_t i = 0;
        for (; i < query.size(); ++i)
            if (!category[i] || Fold(query[i]) != Fold(category[i])) return false;
        return category[i] == 0;
    }
    static void Insert(Buckets& buckets, std::uint32_t hash, std::size_t index) noexcept
    {
        auto slot = hash & (BucketCount - 1);
        while (buckets[slot]) slot = (slot + 1) & (BucketCount - 1);
        buckets[slot] = static_cast<std::uint16_t>(index + 1);
    }
    bool Fail() noexcept
    {
        definitions_.fill(nullptr);
        codes_.fill(0);
        categories_.fill(0);
        count_ = 0;
        return false;
    }

public:
    bool Build(const CatalogView* views, std::size_t viewCount) noexcept
    {
        Fail();
        if (!views && viewCount) return false;
        for (std::size_t v = 0; v < viewCount; ++v)
        {
            const auto& view = views[v];
            if (view.count && !view.entries) return Fail();
            for (std::size_t i = 0; i < view.count; ++i)
            {
                const auto& item = view.entries[i];
                if (count_ == Capacity || !item.code || !item.category[0] ||
                    !std::memchr(item.category, 0, sizeof(item.category)) ||
                    !std::memchr(item.name, 0, sizeof(item.name)) ||
                    !std::memchr(item.directory, 0, sizeof(item.directory)) ||
                    !std::memchr(item.dropModel, 0, sizeof(item.dropModel)) ||
                    Find(item.code) >= 0 || Find(item.category) >= 0)
                    return Fail();
                definitions_[count_] = &item;
                Insert(codes_, HashCode(item.code), count_);
                Insert(categories_, HashCategory(item.category), count_);
                ++count_;
            }
        }
        return true;
    }

    std::size_t Count() const noexcept { return count_; }
    const ItemDefinition* At(std::size_t index) const noexcept
    {
        return index < count_ ? definitions_[index] : nullptr;
    }
    int Find(std::uint32_t code) const noexcept
    {
        if (!code) return -1;
        auto slot = HashCode(code) & (BucketCount - 1);
        while (const auto entry = codes_[slot])
        {
            const auto index = entry - 1;
            if (definitions_[index]->code == code) return index;
            slot = (slot + 1) & (BucketCount - 1);
        }
        return -1;
    }
    int Find(std::string_view category) const noexcept
    {
        if (category.empty() || category.size() >= sizeof(ItemDefinition::category))
            return -1;
        auto slot = HashCategory(category) & (BucketCount - 1);
        while (const auto entry = categories_[slot])
        {
            const auto index = entry - 1;
            if (EqualCategory(category, definitions_[index]->category)) return index;
            slot = (slot + 1) & (BucketCount - 1);
        }
        return -1;
    }
};
}
