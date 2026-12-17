#include "core/simd/SimdBackend.h"

namespace Priston::Simd::Detail
{
// An architecture without vector kernels, or a build that leaves them out: the scalar kernels alone.
const Backend *const *CompiledBackends(std::size_t &count)
{
    count = 0;
    return nullptr;
}
} // namespace Priston::Simd::Detail
