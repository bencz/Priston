#include "core/CpuDetect.h"

#include <intrin.h>

namespace Priston::Detail
{
void CpuIdQuery(int registers[4], int function, int subFunction)
{
    __cpuidex(registers, function, subFunction);
}

std::uint64_t ReadXcr0()
{
    return _xgetbv(0);
}
} // namespace Priston::Detail
