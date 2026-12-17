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
        // Summed from zero as the scalar sum is: 0 + x, spelled so the compiler cannot drop it, makes a zero product +0.
        const __m128d first = _mm_set1_pd(right[column * 4]), zero = _mm_setzero_pd(), sign = _mm_set1_pd(-0.0);
        __m128d low = _mm_mul_pd(columns[0][0], first), high = _mm_mul_pd(columns[0][1], first);
        low = _mm_andnot_pd(_mm_and_pd(_mm_cmpeq_pd(low, zero), sign), low);
        high = _mm_andnot_pd(_mm_and_pd(_mm_cmpeq_pd(high, zero), sign), high);
        for (int k = 1; k < 4; ++k)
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
        // 0 + x, spelled so the compiler cannot drop it: a zero product becomes +0.
        if (FromZero)
            sum = _mm_andnot_ps(_mm_and_ps(_mm_cmpeq_ps(sum, _mm_setzero_ps()), _mm_set1_ps(-0.0f)), sum);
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

// Four boxes per register, one per lane; a plane's sign picks which bound array it reads.
void BoxesIntersectPlanes6(const PlaneSet6 &planes, const float *const *bounds, std::size_t count, std::uint8_t *visible)
{
    const __m128 threshold = _mm_set1_ps(-0.01f);
    std::size_t box = 0;
    for (; box + 4 <= count; box += 4)
    {
        __m128 outside = _mm_setzero_ps();
        for (int plane = 0; plane < 6; ++plane)
        {
            __m128 distance = _mm_set1_ps(planes.offset[plane]);
            for (int component = 0; component < 3; ++component)
            {
                const float *corner = bounds[(planes.selectMaximum[component][plane] ? 3 : 0) + component];
                distance = _mm_add_ps(distance,
                    _mm_mul_ps(_mm_set1_ps(planes.coefficient[component][plane]), _mm_loadu_ps(corner + box)));
            }
            outside = _mm_or_ps(outside, _mm_cmplt_ps(distance, threshold));
        }
        const int mask = _mm_movemask_ps(outside);
        for (int lane = 0; lane < 4; ++lane)
            visible[box + lane] = (mask >> lane) & 1 ? 0 : 1;
    }
    for (; box < count; ++box)
    {
        bool reaches = true;
        for (int plane = 0; plane < 6 && reaches; ++plane)
        {
            float distance = planes.offset[plane];
            for (int component = 0; component < 3; ++component)
                distance += planes.coefficient[component][plane] *
                    bounds[(planes.selectMaximum[component][plane] ? 3 : 0) + component][box];
            reaches = !(distance < -0.01f);
        }
        visible[box] = reaches ? 1 : 0;
    }
}

// Four pixels per register; red and blue swap by shifts and masks (SSE2 has no byte shuffle).
void ConvertTextRow(const std::uint32_t *bgra, std::uint32_t *rgba, std::size_t count, std::size_t *first,
    std::size_t *last)
{
    const __m128i sentinel = _mm_set1_epi32(static_cast<int>(0xff000000u));
    const __m128i green = _mm_set1_epi32(0xff00), low = _mm_set1_epi32(0xff);
    std::size_t begin = 0, end = 0, index = 0;
    bool found = false;
    for (; index + 4 <= count; index += 4)
    {
        const __m128i pixel = _mm_loadu_si128(reinterpret_cast<const __m128i *>(bgra + index));
        const __m128i background = _mm_cmpeq_epi32(pixel, sentinel);
        const __m128i color = _mm_or_si128(_mm_or_si128(_mm_slli_epi32(_mm_and_si128(pixel, low), 16),
            _mm_and_si128(pixel, green)), _mm_and_si128(_mm_srli_epi32(pixel, 16), low));
        _mm_storeu_si128(reinterpret_cast<__m128i *>(rgba + index),
            _mm_or_si128(color, _mm_andnot_si128(background, sentinel)));
        const unsigned ink = ~static_cast<unsigned>(_mm_movemask_ps(_mm_castsi128_ps(background))) & 0xfu;
        if (ink)
        {
            if (!found)
            {
                begin = index + static_cast<std::size_t>(LowestBit(ink));
                found = true;
            }
            end = index + static_cast<std::size_t>(HighestBit(ink, 4)) + 1;
        }
    }
    for (; index < count; ++index)
    {
        const std::uint32_t pixel = bgra[index];
        const bool ink = pixel != 0xff000000u;
        rgba[index] = ((pixel & 0xffu) << 16u) | (pixel & 0xff00u) | ((pixel >> 16u) & 0xffu) | (ink ? 0xff000000u : 0u);
        if (ink)
        {
            if (!found)
            {
                begin = index;
                found = true;
            }
            end = index + 1;
        }
    }
    *first = found ? begin : 0;
    *last = found ? end : 0;
}

// Four output pixels a step: each source row's pixels widened to 16 bits, the rows added, then each pixel pair.
void AverageRgbaQuads(const std::uint8_t *top, const std::uint8_t *bottom, std::uint8_t *out, std::size_t count)
{
    const __m128i zero = _mm_setzero_si128();
    std::size_t index = 0;
    for (; index + 4 <= count; index += 4)
    {
        const auto load = [index](const std::uint8_t *row, int half) {
            return _mm_loadu_si128(reinterpret_cast<const __m128i *>(row + index * 8 + half * 16));
        };
        const __m128i top0 = load(top, 0), top1 = load(top, 1), bottom0 = load(bottom, 0), bottom1 = load(bottom, 1);
        const __m128i rows0 = _mm_add_epi16(_mm_unpacklo_epi8(top0, zero), _mm_unpacklo_epi8(bottom0, zero));
        const __m128i rows1 = _mm_add_epi16(_mm_unpackhi_epi8(top0, zero), _mm_unpackhi_epi8(bottom0, zero));
        const __m128i rows2 = _mm_add_epi16(_mm_unpacklo_epi8(top1, zero), _mm_unpacklo_epi8(bottom1, zero));
        const __m128i rows3 = _mm_add_epi16(_mm_unpackhi_epi8(top1, zero), _mm_unpackhi_epi8(bottom1, zero));
        const __m128i first = _mm_add_epi16(_mm_unpacklo_epi64(rows0, rows1), _mm_unpackhi_epi64(rows0, rows1));
        const __m128i second = _mm_add_epi16(_mm_unpacklo_epi64(rows2, rows3), _mm_unpackhi_epi64(rows2, rows3));
        _mm_storeu_si128(reinterpret_cast<__m128i *>(out + index * 4),
            _mm_packus_epi16(_mm_srli_epi16(first, 2), _mm_srli_epi16(second, 2)));
    }
    ScalarAverageRgbaQuads(top + index * 8, bottom + index * 8, out + index * 4, count - index);
}

void Install(Kernels &kernels)
{
    kernels.averageRgbaQuads = &AverageRgbaQuads;
    kernels.convertTextRow = &ConvertTextRow;
    kernels.boxesIntersectPlanes6 = &BoxesIntersectPlanes6;
    kernels.packAffineRows = &PackAffineRows;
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
