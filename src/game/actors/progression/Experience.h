#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>

namespace Priston::Experience
{
inline constexpr auto Maximum = std::numeric_limits<std::uint64_t>::max();

constexpr std::uint64_t FromWords(std::int32_t low, std::int32_t high) noexcept
{
    return (std::uint64_t{static_cast<std::uint32_t>(high)} << 32) |
           static_cast<std::uint32_t>(low);
}

// Character records and legacy packets retain their two signed 32-bit words.
inline std::int32_t ToWord(std::uint64_t value) noexcept
{
    const auto bits = static_cast<std::uint32_t>(value);
    std::int32_t word;
    std::memcpy(&word, &bits, sizeof(word));
    return word;
}

constexpr std::uint64_t Add(std::uint64_t value, std::uint64_t amount,
                            std::uint64_t ceiling = Maximum) noexcept
{
    return value >= ceiling || amount > ceiling - value ? ceiling : value + amount;
}

constexpr std::uint64_t Subtract(std::uint64_t value, std::uint64_t amount,
                                 std::uint64_t floor = 0) noexcept
{
    return value <= floor || amount > value - floor ? floor : value - amount;
}

constexpr std::uint64_t Percent(std::uint64_t value, int percent) noexcept
{
    if (percent <= 0) return 0;
    const auto multiplier = static_cast<unsigned>(percent);
    const auto whole = value / 100;
    if (whole > Maximum / multiplier) return Maximum;
    return Add(whole * multiplier, (value % 100) * multiplier / 100);
}

// The server's experience event (*EVENT_EXPUP): a percent of every kill's experience, 100 = x1. A server without the
// key, or with a value that is not positive, gives x1.
constexpr std::uint64_t EventExperience(std::uint64_t value, int percent) noexcept
{
    return percent > 0 ? Percent(value, percent) : value;
}

inline double Progress(std::uint64_t value, std::uint64_t lower, std::uint64_t upper) noexcept
{
    if (upper <= lower || value <= lower) return 0.0;
    if (value >= upper) return 1.0;
    return static_cast<double>(value - lower) / static_cast<double>(upper - lower);
}
}
