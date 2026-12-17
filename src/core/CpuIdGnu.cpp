#include "core/CpuDetect.h"

#include <cpuid.h>

namespace Priston::Detail
{
void CpuIdQuery(int registers[4], int function, int subFunction)
{
    unsigned int eax = 0, ebx = 0, ecx = 0, edx = 0;
    __cpuid_count(static_cast<unsigned int>(function), static_cast<unsigned int>(subFunction), eax, ebx, ecx, edx);
    registers[0] = static_cast<int>(eax);
    registers[1] = static_cast<int>(ebx);
    registers[2] = static_cast<int>(ecx);
    registers[3] = static_cast<int>(edx);
}

std::uint64_t ReadXcr0()
{
    unsigned int eax = 0, edx = 0;
    __asm__ volatile("xgetbv" : "=a"(eax), "=d"(edx) : "c"(0));
    return (static_cast<std::uint64_t>(edx) << 32) | eax;
}
} // namespace Priston::Detail
