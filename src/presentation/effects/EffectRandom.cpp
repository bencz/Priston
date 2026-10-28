#include "presentation/effects/EffectRandom.h"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <thread>

namespace Priston::Presentation
{
namespace
{
std::uint64_t Seed()
{
    const auto clock = static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    return (clock ^ std::hash<std::thread::id>{}(std::this_thread::get_id()) * 0x9E3779B97F4A7C15ull) | 1u;
}
}

int EffectRandom()
{
    // xorshift64*
    thread_local std::uint64_t state = Seed();
    state ^= state >> 12;
    state ^= state << 25;
    state ^= state >> 27;
    const std::uint64_t value = (state * 0x2545F4914F6CDD1Dull) >> 32;
    return static_cast<int>(value % (static_cast<std::uint64_t>(RAND_MAX) + 1u));
}

int EffectRandomPos(int minimum, int maximum)
{
    const int span = maximum + 1 - minimum;
    return span == 0 ? maximum : minimum + EffectRandom() % span;
}

float EffectRandomFloatPos(float minimum, float maximum)
{
    const int span = static_cast<int>((maximum - minimum) * 100.0f);
    return span == 0 ? maximum : minimum + static_cast<float>(EffectRandom() % (span + 1)) / 100.0f;
}
}
