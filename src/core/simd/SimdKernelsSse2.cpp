#include "core/simd/SimdBackend.h"

#include <emmintrin.h>

namespace Priston::Simd::Detail
{
namespace
{
void MultiplyColumnMajor4d(const double *left, const double *right, double *out)
{
    const __m128d columns[4][2] = {{_mm_loadu_pd(left), _mm_loadu_pd(left + 2)},
        {_mm_loadu_pd(left + 4), _mm_loadu_pd(left + 6)}, {_mm_loadu_pd(left + 8), _mm_loadu_pd(left + 10)},
        {_mm_loadu_pd(left + 12), _mm_loadu_pd(left + 14)}};
    __m128d result[4][2];
    for (int column = 0; column < 4; ++column)
    {
        // Summed from zero as the scalar sum is, so a negative zero product becomes positive alike.
        __m128d low = _mm_setzero_pd(), high = _mm_setzero_pd();
        for (int k = 0; k < 4; ++k)
        {
            const __m128d factor = _mm_set1_pd(right[column * 4 + k]);
            low = _mm_add_pd(low, _mm_mul_pd(columns[k][0], factor));
            high = _mm_add_pd(high, _mm_mul_pd(columns[k][1], factor));
        }
        result[column][0] = low;
        result[column][1] = high;
    }
    for (int column = 0; column < 4; ++column)
    {
        _mm_storeu_pd(out + column * 4, result[column][0]);
        _mm_storeu_pd(out + column * 4 + 2, result[column][1]);
    }
}

void MultiplyRowMajor4d(const double *a, const double *b, double *out)
{
    const __m128d rows[4][2] = {{_mm_loadu_pd(b), _mm_loadu_pd(b + 2)}, {_mm_loadu_pd(b + 4), _mm_loadu_pd(b + 6)},
        {_mm_loadu_pd(b + 8), _mm_loadu_pd(b + 10)}, {_mm_loadu_pd(b + 12), _mm_loadu_pd(b + 14)}};
    __m128d result[4][2];
    for (int row = 0; row < 4; ++row)
    {
        __m128d low = _mm_mul_pd(_mm_set1_pd(a[row * 4]), rows[0][0]);
        __m128d high = _mm_mul_pd(_mm_set1_pd(a[row * 4]), rows[0][1]);
        for (int k = 1; k < 4; ++k)
        {
            const __m128d factor = _mm_set1_pd(a[row * 4 + k]);
            low = _mm_add_pd(low, _mm_mul_pd(factor, rows[k][0]));
            high = _mm_add_pd(high, _mm_mul_pd(factor, rows[k][1]));
        }
        result[row][0] = low;
        result[row][1] = high;
    }
    for (int row = 0; row < 4; ++row)
    {
        _mm_storeu_pd(out + row * 4, result[row][0]);
        _mm_storeu_pd(out + row * 4 + 2, result[row][1]);
    }
}

template <bool FromZero>
void MultiplyRowMajor4f(const float *a, const float *b, float *out)
{
    const __m128 rows[4] = {_mm_loadu_ps(b), _mm_loadu_ps(b + 4), _mm_loadu_ps(b + 8), _mm_loadu_ps(b + 12)};
    __m128 result[4];
    for (int row = 0; row < 4; ++row)
    {
        __m128 sum = _mm_mul_ps(_mm_set1_ps(a[row * 4]), rows[0]);
        if (FromZero)
            sum = _mm_add_ps(_mm_setzero_ps(), sum);
        for (int k = 1; k < 4; ++k)
            sum = _mm_add_ps(sum, _mm_mul_ps(_mm_set1_ps(a[row * 4 + k]), rows[k]));
        result[row] = sum;
    }
    for (int row = 0; row < 4; ++row)
        _mm_storeu_ps(out + row * 4, result[row]);
}

void FloatToFixed16(const float *in, int *out, float scale)
{
    const __m128 factor = _mm_set1_ps(scale);
    __m128i result[4];
    for (int index = 0; index < 4; ++index)
        result[index] = _mm_cvttps_epi32(_mm_mul_ps(_mm_loadu_ps(in + index * 4), factor));
    for (int index = 0; index < 4; ++index)
        _mm_storeu_si128(reinterpret_cast<__m128i *>(out + index * 4), result[index]);
}

void FixedToFloat16(const int *in, float *out, float divisor)
{
    const __m128 factor = _mm_set1_ps(divisor);
    __m128 result[4];
    for (int index = 0; index < 4; ++index)
        result[index] = _mm_div_ps(
            _mm_cvtepi32_ps(_mm_loadu_si128(reinterpret_cast<const __m128i *>(in + index * 4))), factor);
    for (int index = 0; index < 4; ++index)
        _mm_storeu_ps(out + index * 4, result[index]);
}

void Install(Kernels &kernels)
{
    kernels.multiplyColumnMajor4d = &MultiplyColumnMajor4d;
    kernels.multiplyRowMajor4d = &MultiplyRowMajor4d;
    kernels.multiplyRowMajor4f = &MultiplyRowMajor4f<false>;
    kernels.multiplyRowMajor4fFromZero = &MultiplyRowMajor4f<true>;
    kernels.floatToFixed16 = &FloatToFixed16;
    kernels.fixedToFloat16 = &FixedToFloat16;
}
} // namespace

const Backend sse2Backend{SimdBackend::Sse2, [](const CpuFeatureSet &cpu) { return cpu.sse2; }, &Install};
} // namespace Priston::Simd::Detail
