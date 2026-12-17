#include "core/CpuDetect.h"

#include <cstring>

namespace Priston::Detail
{
namespace
{
bool HasBit(int value, int bit)
{
    return (static_cast<unsigned int>(value) & (1u << bit)) != 0;
}
} // namespace

void DetectArchitecture(CpuFeatureSet &features)
{
    features.architecture = sizeof(void *) == 8 ? CpuArchitecture::X64 : CpuArchitecture::X86;
    int registers[4] = {};
    CpuIdQuery(registers, 0, 0);
    const int maxFunction = registers[0];
    std::memcpy(features.vendor + 0, &registers[1], 4);
    std::memcpy(features.vendor + 4, &registers[3], 4);
    std::memcpy(features.vendor + 8, &registers[2], 4);
    features.vendor[12] = 0;

    bool osAvx512 = false;
    if (maxFunction >= 1)
    {
        CpuIdQuery(registers, 1, 0);
        const int ecx = registers[2];
        const int edx = registers[3];
        features.mmx = HasBit(edx, 23);
        features.sse = HasBit(edx, 25);
        features.sse2 = HasBit(edx, 26);
        features.sse3 = HasBit(ecx, 0);
        features.ssse3 = HasBit(ecx, 9);
        features.sse41 = HasBit(ecx, 19);
        features.sse42 = HasBit(ecx, 20);
        features.aes = HasBit(ecx, 25);
        features.popcnt = HasBit(ecx, 23);
        bool osAvx = false;
        if (HasBit(ecx, 27))
        {
            const std::uint64_t xcr0 = ReadXcr0();
            osAvx = (xcr0 & 0x6) == 0x6;
            // The opmask and the upper halves of the ZMM registers.
            osAvx512 = (xcr0 & 0xe6) == 0xe6;
        }
        features.avx = HasBit(ecx, 28) && osAvx;
        features.fma = HasBit(ecx, 12) && features.avx;
    }
    if (maxFunction >= 7)
    {
        CpuIdQuery(registers, 7, 0);
        const int ebx = registers[1];
        features.avx2 = features.avx && HasBit(ebx, 5);
        features.bmi1 = HasBit(ebx, 3);
        features.bmi2 = HasBit(ebx, 8);
        features.avx512 = features.avx2 && osAvx512 && HasBit(ebx, 16) && HasBit(ebx, 17) && HasBit(ebx, 30) &&
            HasBit(ebx, 31);
    }
    features.preferredSimdBackend = features.avx512 ? SimdBackend::Avx512 : features.avx2 ? SimdBackend::Avx2 :
        features.sse41 ? SimdBackend::Sse41 : features.sse2 ? SimdBackend::Sse2 : features.sse ? SimdBackend::Sse :
        SimdBackend::Scalar;
}
} // namespace Priston::Detail
