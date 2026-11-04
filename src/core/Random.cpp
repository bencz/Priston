#include "core/Random.h"

#include <random>

namespace Priston::Random
{
int Below(int count)
{
    if(count <= 0)
        return 0;
    thread_local std::mt19937 generator{std::random_device{}()};
    return std::uniform_int_distribution<int>(0, count - 1)(generator);
}
} // namespace Priston::Random
