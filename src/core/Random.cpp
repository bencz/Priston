#include "core/Random.h"

#include <random>

namespace Priston::Random
{
namespace
{
std::mt19937 &Generator()
{
    thread_local std::mt19937 generator{std::random_device{}()};
    return generator;
}
} // namespace

int Below(int count)
{
    if(count <= 0)
        return 0;
    return std::uniform_int_distribution<int>(0, count - 1)(Generator());
}

void Seed(unsigned seed)
{
    Generator().seed(seed);
}
} // namespace Priston::Random
