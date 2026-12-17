#pragma once

#include "core/simd/SimdKernels.h"

#include <cstddef>

namespace Priston::Simd::Detail
{
// One instruction set's kernels: whether a CPU can run them, and which entries of the table they replace.
struct Backend
{
    SimdBackend id;
    bool (*supported)(const CpuFeatureSet &cpu);
    void (*install)(Kernels &kernels);
};

void InstallScalar(Kernels &kernels);

// The lowest and highest set bit of a lane mask (value not zero), without instructions the backends do not check for.
inline int LowestBit(unsigned value)
{
    int bit = 0;
    while (!(value & 1u))
    {
        value >>= 1u;
        ++bit;
    }
    return bit;
}

inline int HighestBit(unsigned value, int width = 32)
{
    int bit = width - 1;
    while (!(value & (1u << bit)))
        --bit;
    return bit;
}

// The backends of this executable's architecture, narrowest first (the build adds the file listing them).
const Backend *const *CompiledBackends(std::size_t &count);

extern const Backend sse2Backend;
extern const Backend sse41Backend;
extern const Backend avx2Backend;
extern const Backend avx512Backend;
extern const Backend neonBackend;
} // namespace Priston::Simd::Detail
