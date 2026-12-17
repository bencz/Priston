#include "core/simd/SimdBackend.h"

#include <immintrin.h>

namespace Priston::Simd::Detail
{
namespace
{
void MultiplyColumnMajor4d(const double *left, const double *right, double *out)
{
    const __m256d columns[4] = {_mm256_loadu_pd(left), _mm256_loadu_pd(left + 4), _mm256_loadu_pd(left + 8),
        _mm256_loadu_pd(left + 12)};
    __m256d result[4];
    for (int column = 0; column < 4; ++column)
    {
        __m256d sum = _mm256_setzero_pd();
        for (int k = 0; k < 4; ++k)
            sum = _mm256_add_pd(sum, _mm256_mul_pd(columns[k], _mm256_set1_pd(right[column * 4 + k])));
        result[column] = sum;
    }
    for (int column = 0; column < 4; ++column)
        _mm256_storeu_pd(out + column * 4, result[column]);
}

void MultiplyRowMajor4d(const double *a, const double *b, double *out)
{
    const __m256d rows[4] = {_mm256_loadu_pd(b), _mm256_loadu_pd(b + 4), _mm256_loadu_pd(b + 8),
        _mm256_loadu_pd(b + 12)};
    __m256d result[4];
    for (int row = 0; row < 4; ++row)
    {
        __m256d sum = _mm256_mul_pd(_mm256_set1_pd(a[row * 4]), rows[0]);
        for (int k = 1; k < 4; ++k)
            sum = _mm256_add_pd(sum, _mm256_mul_pd(_mm256_set1_pd(a[row * 4 + k]), rows[k]));
        result[row] = sum;
    }
    for (int row = 0; row < 4; ++row)
        _mm256_storeu_pd(out + row * 4, result[row]);
}

// Two output rows per register: the low half row r, the high half row r + 1.
template <bool FromZero>
void MultiplyRowMajor4f(const float *a, const float *b, float *out)
{
    __m256 rows[4];
    for (int k = 0; k < 4; ++k)
        rows[k] = _mm256_broadcast_ps(reinterpret_cast<const __m128 *>(b + k * 4));
    __m256 result[2];
    for (int pair = 0; pair < 2; ++pair)
    {
        const float *first = a + pair * 8;
        const auto factor = [first](int k) { return _mm256_set_m128(_mm_set1_ps(first[4 + k]), _mm_set1_ps(first[k])); };
        __m256 sum = _mm256_mul_ps(factor(0), rows[0]);
        if (FromZero)
            sum = _mm256_add_ps(_mm256_setzero_ps(), sum);
        for (int k = 1; k < 4; ++k)
            sum = _mm256_add_ps(sum, _mm256_mul_ps(factor(k), rows[k]));
        result[pair] = sum;
    }
    _mm256_storeu_ps(out, result[0]);
    _mm256_storeu_ps(out + 8, result[1]);
}

void MultiplyFixed4(const int *a, const int *b, int *out, int shift)
{
    const __m128i count = _mm_cvtsi32_si128(shift);
    __m256i rows[4];
    for (int k = 0; k < 4; ++k)
        rows[k] = _mm256_broadcastsi128_si256(_mm_loadu_si128(reinterpret_cast<const __m128i *>(b + k * 4)));
    __m256i result[2];
    for (int pair = 0; pair < 2; ++pair)
    {
        const int *first = a + pair * 8;
        __m256i products[4];
        for (int k = 0; k < 4; ++k)
            products[k] = _mm256_sra_epi32(
                _mm256_mullo_epi32(_mm256_set_m128i(_mm_set1_epi32(first[4 + k]), _mm_set1_epi32(first[k])), rows[k]),
                count);
        result[pair] = _mm256_add_epi32(_mm256_add_epi32(_mm256_add_epi32(products[0], products[1]), products[2]),
            products[3]);
    }
    _mm256_storeu_si256(reinterpret_cast<__m256i *>(out), result[0]);
    _mm256_storeu_si256(reinterpret_cast<__m256i *>(out + 8), result[1]);
}

void FloatToFixed16(const float *in, int *out, float scale)
{
    const __m256 factor = _mm256_set1_ps(scale);
    const __m256i low = _mm256_cvttps_epi32(_mm256_mul_ps(_mm256_loadu_ps(in), factor));
    const __m256i high = _mm256_cvttps_epi32(_mm256_mul_ps(_mm256_loadu_ps(in + 8), factor));
    _mm256_storeu_si256(reinterpret_cast<__m256i *>(out), low);
    _mm256_storeu_si256(reinterpret_cast<__m256i *>(out + 8), high);
}

void FixedToFloat16(const int *in, float *out, float divisor)
{
    const __m256 factor = _mm256_set1_ps(divisor);
    const __m256 low = _mm256_div_ps(_mm256_cvtepi32_ps(_mm256_loadu_si256(reinterpret_cast<const __m256i *>(in))),
        factor);
    const __m256 high = _mm256_div_ps(
        _mm256_cvtepi32_ps(_mm256_loadu_si256(reinterpret_cast<const __m256i *>(in + 8))), factor);
    _mm256_storeu_ps(out, low);
    _mm256_storeu_ps(out + 8, high);
}

void Install(Kernels &kernels)
{
    kernels.multiplyColumnMajor4d = &MultiplyColumnMajor4d;
    kernels.multiplyRowMajor4d = &MultiplyRowMajor4d;
    kernels.multiplyRowMajor4f = &MultiplyRowMajor4f<false>;
    kernels.multiplyRowMajor4fFromZero = &MultiplyRowMajor4f<true>;
    kernels.multiplyFixed4 = &MultiplyFixed4;
    kernels.floatToFixed16 = &FloatToFixed16;
    kernels.fixedToFloat16 = &FixedToFloat16;
}
} // namespace

const Backend avx2Backend{SimdBackend::Avx2, [](const CpuFeatureSet &cpu) { return cpu.avx2; }, &Install};
} // namespace Priston::Simd::Detail
