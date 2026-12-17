#include "core/simd/SimdBackend.h"

#include <smmintrin.h>

namespace Priston::Simd::Detail
{
namespace
{
void MultiplyFixed4(const int *a, const int *b, int *out, int shift)
{
    // Each lane is an output column: the 32-bit product wraps and shifts before the sum, as the scalar code does.
    const __m128i count = _mm_cvtsi32_si128(shift);
    const __m128i rows[4] = {_mm_loadu_si128(reinterpret_cast<const __m128i *>(b)),
        _mm_loadu_si128(reinterpret_cast<const __m128i *>(b + 4)),
        _mm_loadu_si128(reinterpret_cast<const __m128i *>(b + 8)),
        _mm_loadu_si128(reinterpret_cast<const __m128i *>(b + 12))};
    __m128i result[4];
    for (int row = 0; row < 4; ++row)
    {
        __m128i products[4];
        for (int k = 0; k < 4; ++k)
            products[k] = _mm_sra_epi32(_mm_mullo_epi32(_mm_set1_epi32(a[row * 4 + k]), rows[k]), count);
        result[row] = _mm_add_epi32(_mm_add_epi32(_mm_add_epi32(products[0], products[1]), products[2]), products[3]);
    }
    for (int row = 0; row < 4; ++row)
        _mm_storeu_si128(reinterpret_cast<__m128i *>(out + row * 4), result[row]);
}

void Install(Kernels &kernels)
{
    kernels.multiplyFixed4 = &MultiplyFixed4;
}
} // namespace

const Backend sse41Backend{SimdBackend::Sse41, [](const CpuFeatureSet &cpu) { return cpu.sse41; }, &Install};
} // namespace Priston::Simd::Detail
