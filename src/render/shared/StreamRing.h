#pragma once

#include <cstddef>

namespace Priston::Render
{
// Element offsets into one persistent dynamic buffer. Ranges are only appended,
// so earlier ranges stay valid for in-flight draws; the storage is replaced
// (D3D11 DISCARD, GL orphan) only when a range would pass the end.
class StreamRing
{
public:
    struct Range
    {
        std::size_t first = 0;
        bool replace = false;
    };

    explicit constexpr StreamRing(std::size_t capacity) noexcept : capacity_(capacity) {}

    // count must not exceed the capacity; callers split larger streams.
    Range Allocate(std::size_t count) noexcept
    {
        if(cursor_ == 0 || cursor_ + count > capacity_)
        {
            cursor_ = count;
            return {0, true};
        }
        const Range range{cursor_, false};
        cursor_ += count;
        return range;
    }
    // The storage was recreated or its contents are unknown.
    void Reset() noexcept { cursor_ = 0; }
    std::size_t Capacity() const noexcept { return capacity_; }

private:
    std::size_t capacity_;
    std::size_t cursor_ = 0;
};
}
