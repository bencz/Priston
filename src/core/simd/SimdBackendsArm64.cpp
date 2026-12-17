#include "core/simd/SimdBackend.h"

namespace Priston::Simd::Detail
{
const Backend *const *CompiledBackends(std::size_t &count)
{
    static const Backend *const backends[] = {&neonBackend};
    count = sizeof(backends) / sizeof(backends[0]);
    return backends;
}
} // namespace Priston::Simd::Detail
