#pragma once

#include <cstddef>
#include <cstring>

// Copies bounded by the destination array: a pointer destination does not compile, so the bound is always the
// array's own size. The text is cut where it does not fit and always ends in a terminator.
namespace Priston::Text
{
template<std::size_t Size> constexpr std::size_t Capacity(const char (&)[Size])
{
    static_assert(Size > 0, "a text needs room for its terminator");
    return Size;
}

// False when the source was cut.
inline bool CopyBounded(char *destination, std::size_t size, const char *source)
{
    std::size_t length = 0;
    if (source)
        while (length + 1 < size && source[length])
            ++length;
    std::memmove(destination, source ? source : "", length);
    destination[length] = 0;
    return !source || source[length] == 0;
}

template<std::size_t Size> bool Copy(char (&destination)[Size], const char *source)
{
    return CopyBounded(destination, Capacity(destination), source);
}

template<std::size_t Size> bool Append(char (&destination)[Size], const char *source)
{
    std::size_t used = 0;
    while (used + 1 < Size && destination[used])
        ++used;
    return CopyBounded(destination + used, Size - used, source);
}
}
