#include "core/simd/SimdBackend.h"

#include <immintrin.h>

namespace Priston::Simd::Detail
{
namespace
{
// Two result columns per register; every left column repeated in both halves.
void MultiplyColumnMajor4d(const double *left, const double *right, double *out)
{
    __m512d columns[4];
    for (int k = 0; k < 4; ++k)
        columns[k] = _mm512_broadcast_f64x4(_mm256_loadu_pd(left + k * 4));
    __m512d result[2];
    for (int pair = 0; pair < 2; ++pair)
    {
        const int column = pair * 2;
        __m512d sum = _mm512_setzero_pd();
        for (int k = 0; k < 4; ++k)
            sum = _mm512_add_pd(sum, _mm512_mul_pd(columns[k], _mm512_insertf64x4(
                _mm512_set1_pd(right[column * 4 + k]), _mm256_set1_pd(right[(column + 1) * 4 + k]), 1)));
        result[pair] = sum;
    }
    _mm512_storeu_pd(out, result[0]);
    _mm512_storeu_pd(out + 8, result[1]);
}

// Two output rows per register.
void MultiplyRowMajor4d(const double *a, const double *b, double *out)
{
    __m512d rows[4];
    for (int k = 0; k < 4; ++k)
        rows[k] = _mm512_broadcast_f64x4(_mm256_loadu_pd(b + k * 4));
    __m512d result[2];
    for (int pair = 0; pair < 2; ++pair)
    {
        const double *first = a + pair * 8;
        const auto factor = [first](int k) {
            return _mm512_insertf64x4(_mm512_set1_pd(first[k]), _mm256_set1_pd(first[4 + k]), 1);
        };
        __m512d sum = _mm512_mul_pd(factor(0), rows[0]);
        for (int k = 1; k < 4; ++k)
            sum = _mm512_add_pd(sum, _mm512_mul_pd(factor(k), rows[k]));
        result[pair] = sum;
    }
    _mm512_storeu_pd(out, result[0]);
    _mm512_storeu_pd(out + 8, result[1]);
}

// All four output rows in one register, a quarter each.
__m512 RowFactors(const float *a, int k)
{
    __m512 factor = _mm512_castps128_ps512(_mm_set1_ps(a[k]));
    factor = _mm512_insertf32x4(factor, _mm_set1_ps(a[4 + k]), 1);
    factor = _mm512_insertf32x4(factor, _mm_set1_ps(a[8 + k]), 2);
    return _mm512_insertf32x4(factor, _mm_set1_ps(a[12 + k]), 3);
}

template <bool FromZero>
void MultiplyRowMajor4f(const float *a, const float *b, float *out)
{
    __m512 sum = _mm512_mul_ps(RowFactors(a, 0), _mm512_broadcast_f32x4(_mm_loadu_ps(b)));
    if (FromZero)
        sum = _mm512_add_ps(_mm512_setzero_ps(), sum);
    for (int k = 1; k < 4; ++k)
        sum = _mm512_add_ps(sum, _mm512_mul_ps(RowFactors(a, k), _mm512_broadcast_f32x4(_mm_loadu_ps(b + k * 4))));
    _mm512_storeu_ps(out, sum);
}

void MultiplyFixed4(const int *a, const int *b, int *out, int shift)
{
    const __m128i count = _mm_cvtsi32_si128(shift);
    __m512i products[4];
    for (int k = 0; k < 4; ++k)
    {
        __m512i factor = _mm512_castsi128_si512(_mm_set1_epi32(a[k]));
        factor = _mm512_inserti32x4(factor, _mm_set1_epi32(a[4 + k]), 1);
        factor = _mm512_inserti32x4(factor, _mm_set1_epi32(a[8 + k]), 2);
        factor = _mm512_inserti32x4(factor, _mm_set1_epi32(a[12 + k]), 3);
        const __m512i row = _mm512_broadcast_i32x4(_mm_loadu_si128(reinterpret_cast<const __m128i *>(b + k * 4)));
        products[k] = _mm512_sra_epi32(_mm512_mullo_epi32(factor, row), count);
    }
    _mm512_storeu_si512(out, _mm512_add_epi32(_mm512_add_epi32(_mm512_add_epi32(products[0], products[1]), products[2]),
        products[3]));
}

void FloatToFixed16(const float *in, int *out, float scale)
{
    _mm512_storeu_si512(out, _mm512_cvttps_epi32(_mm512_mul_ps(_mm512_loadu_ps(in), _mm512_set1_ps(scale))));
}

void FixedToFloat16(const int *in, float *out, float divisor)
{
    _mm512_storeu_ps(out, _mm512_div_ps(_mm512_cvtepi32_ps(_mm512_loadu_si512(in)), _mm512_set1_ps(divisor)));
}

// Sixteen boxes per register, one per lane; the last group loads only its boxes through a mask.
void BoxesIntersectPlanes6(const PlaneSet6 &planes, const float *const *bounds, std::size_t count, std::uint8_t *visible)
{
    const __m512 threshold = _mm512_set1_ps(-0.01f);
    for (std::size_t box = 0; box < count; box += 16)
    {
        const std::size_t lanes = count - box < 16 ? count - box : 16;
        const __mmask16 present = static_cast<__mmask16>((1u << lanes) - 1u);
        __mmask16 outside = 0;
        for (int plane = 0; plane < 6; ++plane)
        {
            __m512 distance = _mm512_set1_ps(planes.offset[plane]);
            for (int component = 0; component < 3; ++component)
            {
                const float *corner = bounds[(planes.selectMaximum[component][plane] ? 3 : 0) + component];
                distance = _mm512_add_ps(distance, _mm512_mul_ps(_mm512_set1_ps(planes.coefficient[component][plane]),
                    _mm512_maskz_loadu_ps(present, corner + box)));
            }
            outside |= _mm512_mask_cmp_ps_mask(present, distance, threshold, _CMP_LT_OQ);
        }
        // Each lane's verdict as a byte: 1 where no plane rejected it.
        const __m128i bytes = _mm_maskz_set1_epi8(static_cast<__mmask16>(~outside & present), 1);
        _mm_mask_storeu_epi8(visible + box, present, bytes);
    }
}

void Install(Kernels &kernels)
{
    kernels.boxesIntersectPlanes6 = &BoxesIntersectPlanes6;
    kernels.multiplyColumnMajor4d = &MultiplyColumnMajor4d;
    kernels.multiplyRowMajor4d = &MultiplyRowMajor4d;
    kernels.multiplyRowMajor4f = &MultiplyRowMajor4f<false>;
    kernels.multiplyRowMajor4fFromZero = &MultiplyRowMajor4f<true>;
    kernels.multiplyFixed4 = &MultiplyFixed4;
    kernels.floatToFixed16 = &FloatToFixed16;
    kernels.fixedToFloat16 = &FixedToFloat16;
}
} // namespace

const Backend avx512Backend{SimdBackend::Avx512, [](const CpuFeatureSet &cpu) { return cpu.avx512; }, &Install};
} // namespace Priston::Simd::Detail
