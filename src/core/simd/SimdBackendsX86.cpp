#include "core/simd/SimdBackend.h"

namespace Priston::Simd::Detail
{
const Backend *const *CompiledBackends(std::size_t &count)
{
    static const Backend *const backends[] = {&sse2Backend, &sse41Backend, &avx2Backend, &avx512Backend};
    count = sizeof(backends) / sizeof(backends[0]);
    return backends;
}
} // namespace Priston::Simd::Detail
