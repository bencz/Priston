#include "core/simd/SimdBackend.h"

#include <mutex>

namespace Priston::Simd
{
namespace
{
// Applies the scalar kernels, then every supported backend up to last (all of them when last is null).
SimdBackend Build(const CpuFeatureSet &cpu, const SimdBackend *last, Kernels &kernels)
{
    kernels = {};
    Detail::InstallScalar(kernels);
    SimdBackend chosen = SimdBackend::Scalar;
    if (last && *last == SimdBackend::Scalar)
    {
        kernels.backend = chosen;
        return chosen;
    }
    std::size_t count = 0;
    const Detail::Backend *const *backends = Detail::CompiledBackends(count);
    for (std::size_t index = 0; index < count; ++index)
    {
        const Detail::Backend &backend = *backends[index];
        if (backend.supported(cpu))
        {
            backend.install(kernels);
            chosen = backend.id;
        }
        if (last && backend.id == *last)
            break;
    }
    kernels.backend = chosen;
    return chosen;
}
} // namespace

const Kernels &Active()
{
    static Kernels active;
    static std::once_flag chosen;
    std::call_once(chosen, [] { Build(GetCpuFeatures(), nullptr, active); });
    return active;
}

bool KernelsFor(SimdBackend backend, Kernels &kernels)
{
    return Build(GetCpuFeatures(), &backend, kernels) == backend;
}
} // namespace Priston::Simd
