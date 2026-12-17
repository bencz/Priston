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

// Lanes are two rows of one column: unpacked into two columns of one row.
bool PackAffineRows(const double *columnMajor, float *rows)
{
    __m128d columns[4][2];
    for (int k = 0; k < 4; ++k)
    {
        columns[k][0] = _mm_loadu_pd(columnMajor + k * 4);
        columns[k][1] = _mm_loadu_pd(columnMajor + k * 4 + 2);
    }
    const __m128d sign = _mm_set1_pd(-0.0);
    const __m128d limit = _mm_set1_pd(3.4028234663852886e38);
    __m128d values[6] = {_mm_unpacklo_pd(columns[0][0], columns[1][0]), _mm_unpacklo_pd(columns[2][0], columns[3][0]),
        _mm_unpackhi_pd(columns[0][0], columns[1][0]), _mm_unpackhi_pd(columns[2][0], columns[3][0]),
        _mm_unpacklo_pd(columns[0][1], columns[1][1]), _mm_unpacklo_pd(columns[2][1], columns[3][1])};
    int valid = 3;
    for (const __m128d value : values)
        valid &= _mm_movemask_pd(_mm_cmple_pd(_mm_andnot_pd(sign, value), limit));
    if (valid != 3)
        return false;
    for (int row = 0; row < 3; ++row)
        _mm_storeu_ps(rows + row * 4, _mm_movelh_ps(_mm_cvtpd_ps(values[row * 2]), _mm_cvtpd_ps(values[row * 2 + 1])));
    return true;
}

// Two axes per register (the third pair repeats axis 2).
bool BoneBoxBounds(const float *matrix, const float *boxMinimum, const float *boxMaximum, float *low, float *high)
{
    const __m128d sign = _mm_set1_pd(-0.0);
    const __m128d widen = _mm_set1_pd(32.0 * 1.1920928955078125e-07);
    const __m128d unit = _mm_set1_pd(1.0 / 256.0);
    const __m128 limit = _mm_set1_ps(3.40282347e38f);
    const int axes[2][2] = {{0, 1}, {2, 2}};
    for (int pair = 0; pair < 2; ++pair)
    {
        const int first = axes[pair][0], second = axes[pair][1];
        __m128d minimum = _mm_set_pd(matrix[second * 4 + 3], matrix[first * 4 + 3]);
        __m128d maximum = minimum;
        __m128d magnitude = _mm_andnot_pd(sign, minimum);
        for (int component = 0; component < 3; ++component)
        {
            const __m128d coefficient = _mm_set_pd(matrix[second * 4 + component], matrix[first * 4 + component]);
            const __m128d a = _mm_mul_pd(coefficient, _mm_set1_pd(boxMinimum[component]));
            const __m128d b = _mm_mul_pd(coefficient, _mm_set1_pd(boxMaximum[component]));
            // std::min(a, b) is b < a ? b : a, and std::max(a, b) is a < b ? b : a.
            minimum = _mm_add_pd(minimum, _mm_min_pd(b, a));
            maximum = _mm_add_pd(maximum, _mm_max_pd(b, a));
            magnitude = _mm_add_pd(magnitude, _mm_max_pd(_mm_andnot_pd(sign, b), _mm_andnot_pd(sign, a)));
        }
        const __m128d margin = _mm_add_pd(_mm_mul_pd(magnitude, widen), unit);
        const __m128 lows = _mm_cvtpd_ps(_mm_sub_pd(minimum, margin));
        const __m128 highs = _mm_cvtpd_ps(_mm_add_pd(maximum, margin));
        const __m128 fine = _mm_and_ps(_mm_and_ps(_mm_cmple_ps(_mm_andnot_ps(_mm_set1_ps(-0.0f), lows), limit),
            _mm_cmple_ps(_mm_andnot_ps(_mm_set1_ps(-0.0f), highs), limit)), _mm_cmple_ps(lows, highs));
        const int needed = pair == 0 ? 3 : 1;
        if ((_mm_movemask_ps(fine) & needed) != needed)
            return false;
        float lowValues[4], highValues[4];
        _mm_storeu_ps(lowValues, lows);
        _mm_storeu_ps(highValues, highs);
        low[first] = lowValues[0];
        high[first] = highValues[0];
        if (pair == 0)
        {
            low[second] = lowValues[1];
            high[second] = highValues[1];
        }
    }
    return true;
}

void Install(Kernels &kernels)
{
    kernels.packAffineRows = &PackAffineRows;
    kernels.boneBoxBounds = &BoneBoxBounds;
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
