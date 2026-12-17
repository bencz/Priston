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
        const auto factor = [right, column](int k) {
            return _mm512_insertf64x4(_mm512_set1_pd(right[column * 4 + k]), _mm256_set1_pd(right[(column + 1) * 4 + k]), 1);
        };
        // Summed from zero as the scalar sum is: 0 + x, spelled so the compiler cannot drop it, makes a zero product +0.
        __m512d sum = _mm512_mul_pd(columns[0], factor(0));
        sum = _mm512_mask_blend_pd(_mm512_cmp_pd_mask(sum, _mm512_setzero_pd(), _CMP_EQ_OQ), sum, _mm512_setzero_pd());
        for (int k = 1; k < 4; ++k)
            sum = _mm512_add_pd(sum, _mm512_mul_pd(columns[k], factor(k)));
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
    // 0 + x, spelled so the compiler cannot drop it: a zero product becomes +0.
    if (FromZero)
        sum = _mm512_mask_blend_ps(_mm512_cmp_ps_mask(sum, _mm512_setzero_ps(), _CMP_EQ_OQ), sum, _mm512_setzero_ps());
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

// One matrix in a 256-bit register, for the last of an odd count.
bool PackAffineRowsOne(const double *columnMajor, float *rows)
{
    const __m256d c0 = _mm256_loadu_pd(columnMajor), c1 = _mm256_loadu_pd(columnMajor + 4);
    const __m256d c2 = _mm256_loadu_pd(columnMajor + 8), c3 = _mm256_loadu_pd(columnMajor + 12);
    const __m256d t0 = _mm256_unpacklo_pd(c0, c1), t1 = _mm256_unpackhi_pd(c0, c1);
    const __m256d t2 = _mm256_unpacklo_pd(c2, c3), t3 = _mm256_unpackhi_pd(c2, c3);
    const __m256d values[3] = {_mm256_permute2f128_pd(t0, t2, 0x20), _mm256_permute2f128_pd(t1, t3, 0x20),
        _mm256_permute2f128_pd(t0, t2, 0x31)};
    for (const __m256d value : values)
        if (_mm256_cmp_pd_mask(_mm256_andnot_pd(_mm256_set1_pd(-0.0), value), _mm256_set1_pd(3.4028234663852886e38),
                _CMP_LE_OQ) != 0xf)
            return false;
    for (int row = 0; row < 3; ++row)
        _mm_storeu_ps(rows + row * 4, _mm256_cvtpd_ps(values[row]));
    return true;
}

// Two matrices per register: matrix A in the low half, B in the high half; the AVX2 transposition within each half.
bool PackAffineRowsMany(const double *const *matrices, std::size_t count, float *rows)
{
    const __m512d sign = _mm512_set1_pd(-0.0);
    const __m512d limit = _mm512_set1_pd(3.4028234663852886e38);
    const __m512i lowRows = _mm512_setr_epi64(0, 1, 8, 9, 4, 5, 12, 13);
    const __m512i highRows = _mm512_setr_epi64(2, 3, 10, 11, 6, 7, 14, 15);
    std::size_t index = 0;
    for (; index + 2 <= count; index += 2)
    {
        const double *a = matrices[index], *b = matrices[index + 1];
        __m512d columns[4];
        for (int k = 0; k < 4; ++k)
            columns[k] = _mm512_insertf64x4(_mm512_castpd256_pd512(_mm256_loadu_pd(a + k * 4)),
                _mm256_loadu_pd(b + k * 4), 1);
        const __m512d t0 = _mm512_unpacklo_pd(columns[0], columns[1]), t1 = _mm512_unpackhi_pd(columns[0], columns[1]);
        const __m512d t2 = _mm512_unpacklo_pd(columns[2], columns[3]), t3 = _mm512_unpackhi_pd(columns[2], columns[3]);
        const __m512d values[3] = {_mm512_permutex2var_pd(t0, lowRows, t2), _mm512_permutex2var_pd(t1, lowRows, t3),
            _mm512_permutex2var_pd(t0, highRows, t2)};
        for (const __m512d value : values)
            if (_mm512_cmp_pd_mask(_mm512_andnot_pd(sign, value), limit, _CMP_LE_OQ) != 0xff)
                return false;
        for (int row = 0; row < 3; ++row)
        {
            const __m256 converted = _mm512_cvtpd_ps(values[row]);
            _mm_storeu_ps(rows + index * 12 + row * 4, _mm256_castps256_ps128(converted));
            _mm_storeu_ps(rows + (index + 1) * 12 + row * 4, _mm256_extractf128_ps(converted, 1));
        }
    }
    return index == count || PackAffineRowsOne(matrices[index], rows + index * 12);
}

// Eight boxes per register, one per lane, in double; the last group gathers and loads only its boxes through a mask.
void BoneBoxesBounds(const float *palette, const std::uint32_t *bones, const float *const *boxMinimum,
    const float *const *boxMaximum, std::size_t count, float *const *low, float *const *high, std::uint8_t *valid)
{
    const __m512d sign = _mm512_set1_pd(-0.0);
    const __m512d widen = _mm512_set1_pd(32.0 * 1.1920928955078125e-07);
    const __m512d unit = _mm512_set1_pd(1.0 / 256.0);
    const __m256 limit = _mm256_set1_ps(3.40282347e38f);
    const __m256 floatSign = _mm256_set1_ps(-0.0f);
    for (std::size_t box = 0; box < count; box += 8)
    {
        const std::size_t lanes = count - box < 8 ? count - box : 8;
        const __mmask8 present = static_cast<__mmask8>((1u << lanes) - 1u);
        const __m256i base = _mm256_mullo_epi32(_mm256_maskz_loadu_epi32(present, bones + box), _mm256_set1_epi32(12));
        __m512d minimumBox[3], maximumBox[3];
        for (int component = 0; component < 3; ++component)
        {
            minimumBox[component] = _mm512_cvtps_pd(_mm256_maskz_loadu_ps(present, boxMinimum[component] + box));
            maximumBox[component] = _mm512_cvtps_pd(_mm256_maskz_loadu_ps(present, boxMaximum[component] + box));
        }
        __mmask8 fine = present;
        for (int axis = 0; axis < 3; ++axis)
        {
            const auto gather = [&](int offset) {
                return _mm512_cvtps_pd(_mm256_mmask_i32gather_ps(_mm256_setzero_ps(), present,
                    _mm256_add_epi32(base, _mm256_set1_epi32(offset)), palette, 4));
            };
            __m512d minimum = gather(axis * 4 + 3);
            __m512d maximum = minimum;
            __m512d magnitude = _mm512_andnot_pd(sign, minimum);
            for (int component = 0; component < 3; ++component)
            {
                const __m512d coefficient = gather(axis * 4 + component);
                const __m512d a = _mm512_mul_pd(coefficient, minimumBox[component]);
                const __m512d b = _mm512_mul_pd(coefficient, maximumBox[component]);
                minimum = _mm512_add_pd(minimum, _mm512_min_pd(b, a));
                maximum = _mm512_add_pd(maximum, _mm512_max_pd(b, a));
                magnitude = _mm512_add_pd(magnitude, _mm512_max_pd(_mm512_andnot_pd(sign, b), _mm512_andnot_pd(sign, a)));
            }
            const __m512d margin = _mm512_add_pd(_mm512_mul_pd(magnitude, widen), unit);
            const __m256 lows = _mm512_cvtpd_ps(_mm512_sub_pd(minimum, margin));
            const __m256 highs = _mm512_cvtpd_ps(_mm512_add_pd(maximum, margin));
            fine &= _mm256_cmp_ps_mask(_mm256_andnot_ps(floatSign, lows), limit, _CMP_LE_OQ) &
                _mm256_cmp_ps_mask(_mm256_andnot_ps(floatSign, highs), limit, _CMP_LE_OQ) &
                _mm256_cmp_ps_mask(lows, highs, _CMP_LE_OQ);
            _mm256_mask_storeu_ps(low[axis] + box, present, lows);
            _mm256_mask_storeu_ps(high[axis] + box, present, highs);
        }
        for (std::size_t lane = 0; lane < lanes; ++lane)
            valid[box + lane] = (fine >> lane) & 1;
    }
}

// Sixteen pixels per register; the last group through a mask.
void ConvertTextRow(const std::uint32_t *bgra, std::uint32_t *rgba, std::size_t count, std::size_t *first,
    std::size_t *last)
{
    const __m512i sentinel = _mm512_set1_epi32(static_cast<int>(0xff000000u));
    // Per pixel the bytes 2, 1, 0 (red, green, blue) and a zero alpha.
    const __m512i swap = _mm512_set4_epi32(static_cast<int>(0x800c0d0eu), static_cast<int>(0x8008090au),
        static_cast<int>(0x80040506u), static_cast<int>(0x80000102u));
    std::size_t begin = 0, end = 0;
    bool found = false;
    for (std::size_t index = 0; index < count; index += 16)
    {
        const std::size_t lanes = count - index < 16 ? count - index : 16;
        const __mmask16 present = static_cast<__mmask16>((1u << lanes) - 1u);
        const __m512i pixel = _mm512_maskz_loadu_epi32(present, bgra + index);
        const __mmask16 ink = _mm512_mask_cmpneq_epi32_mask(present, pixel, sentinel);
        _mm512_mask_storeu_epi32(rgba + index, present,
            _mm512_mask_or_epi32(_mm512_shuffle_epi8(pixel, swap), ink, _mm512_shuffle_epi8(pixel, swap), sentinel));
        if (ink)
        {
            if (!found)
            {
                begin = index + static_cast<std::size_t>(LowestBit(ink));
                found = true;
            }
            end = index + static_cast<std::size_t>(HighestBit(ink, 16)) + 1;
        }
    }
    *first = found ? begin : 0;
    *last = found ? end : 0;
}

// Sixteen pixels a step: their 48 bytes in one load (a plain one while 64 bytes remain, else masked), each group of
// three dwords moved to its own lane, then shuffled to RGBA; the last step stores only the pixels left.
void BgrToRgba(const std::uint8_t *bgr, std::uint8_t *rgba, std::size_t count)
{
    const __m512i spread = _mm512_setr_epi32(0, 1, 2, 0, 3, 4, 5, 0, 6, 7, 8, 0, 9, 10, 11, 0);
    const __m512i order = _mm512_broadcast_i32x4(_mm_setr_epi8(2, 1, 0, -128, 5, 4, 3, -128, 8, 7, 6, -128, 11, 10, 9, -128));
    const __m512i alpha = _mm512_set1_epi32(static_cast<int>(0xff000000u));
    const auto convert = [&](__m512i source) {
        return _mm512_or_si512(_mm512_shuffle_epi8(_mm512_permutexvar_epi32(spread, source), order), alpha);
    };
    std::size_t index = 0;
    for (; index + 22 <= count; index += 16)
        _mm512_storeu_si512(rgba + index * 4, convert(_mm512_loadu_si512(bgr + index * 3)));
    for (; index < count; index += 16)
    {
        const std::size_t pixels = count - index < 16 ? count - index : 16;
        const __m512i source = _mm512_maskz_loadu_epi8((~0ull) >> (64 - pixels * 3), bgr + index * 3);
        _mm512_mask_storeu_epi32(rgba + index * 4, static_cast<__mmask16>((1u << pixels) - 1u), convert(source));
    }
}

std::uint32_t BgraToRgba(const std::uint8_t *bgra, std::uint8_t *rgba, std::size_t count, bool opaque)
{
    const __m512i order = _mm512_broadcast_i32x4(_mm_setr_epi8(2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15));
    const __m512i alpha = _mm512_set1_epi32(opaque ? static_cast<int>(0xff000000u) : 0);
    __m512i all = _mm512_set1_epi32(-1), any = _mm512_setzero_si512();
    for (std::size_t index = 0; index < count; index += 16)
    {
        const std::size_t pixels = count - index < 16 ? count - index : 16;
        const __mmask16 lanes = static_cast<__mmask16>((1u << pixels) - 1u);
        const __m512i source = _mm512_maskz_loadu_epi32(lanes, bgra + index * 4);
        all = _mm512_mask_and_epi32(all, lanes, all, source);
        any = _mm512_or_si512(any, source);
        _mm512_mask_storeu_epi32(rgba + index * 4, lanes, _mm512_or_si512(_mm512_shuffle_epi8(source, order), alpha));
    }
    return (static_cast<std::uint32_t>(_mm512_reduce_and_epi32(all)) >> 24u) |
        ((static_cast<std::uint32_t>(_mm512_reduce_or_epi32(any)) >> 24u) << 8u);
}

// Sixteen output pixels a step. The in-lane unpacks leave output 4j + k in dword 4k + j, which one permute puts in
// order; the last step loads and stores only the pixels left.
void AverageRgbaQuads(const std::uint8_t *top, const std::uint8_t *bottom, std::uint8_t *out, std::size_t count)
{
    const __m512i order = _mm512_setr_epi32(0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15);
    const auto average = [&order](__m512i upper0, __m512i upper1, __m512i lower0, __m512i lower1) {
        const auto widen = [](__m512i upper, __m512i lower, int half) {
            const auto part = [half](__m512i value) {
                return _mm512_cvtepu8_epi16(half ? _mm512_extracti64x4_epi64(value, 1) : _mm512_castsi512_si256(value));
            };
            return _mm512_add_epi16(part(upper), part(lower));
        };
        const __m512i rows0 = widen(upper0, lower0, 0), rows1 = widen(upper0, lower0, 1);
        const __m512i rows2 = widen(upper1, lower1, 0), rows3 = widen(upper1, lower1, 1);
        const __m512i first = _mm512_add_epi16(_mm512_unpacklo_epi64(rows0, rows1), _mm512_unpackhi_epi64(rows0, rows1));
        const __m512i second = _mm512_add_epi16(_mm512_unpacklo_epi64(rows2, rows3), _mm512_unpackhi_epi64(rows2, rows3));
        return _mm512_permutexvar_epi32(order, _mm512_packus_epi16(_mm512_srli_epi16(first, 2), _mm512_srli_epi16(second, 2)));
    };
    std::size_t index = 0;
    for (; index + 16 <= count; index += 16)
    {
        const std::uint8_t *upper = top + index * 8, *lower = bottom + index * 8;
        _mm512_storeu_si512(out + index * 4, average(_mm512_loadu_si512(upper), _mm512_loadu_si512(upper + 64),
            _mm512_loadu_si512(lower), _mm512_loadu_si512(lower + 64)));
    }
    if (index < count)
    {
        const std::size_t pixels = count - index, bytes = pixels * 8;
        const __mmask64 firstHalf = bytes >= 64 ? ~0ull : (~0ull) >> (64 - bytes);
        const __mmask64 secondHalf = bytes > 64 ? (~0ull) >> (128 - bytes) : 0;
        const std::uint8_t *upper = top + index * 8, *lower = bottom + index * 8;
        _mm512_mask_storeu_epi32(out + index * 4, static_cast<__mmask16>((1u << pixels) - 1u),
            average(_mm512_maskz_loadu_epi8(firstHalf, upper), _mm512_maskz_loadu_epi8(secondHalf, upper + 64),
                _mm512_maskz_loadu_epi8(firstHalf, lower), _mm512_maskz_loadu_epi8(secondHalf, lower + 64)));
    }
}

void Install(Kernels &kernels)
{
    kernels.bgrToRgba = &BgrToRgba;
    kernels.bgraToRgba = &BgraToRgba;
    kernels.averageRgbaQuads = &AverageRgbaQuads;
    kernels.convertTextRow = &ConvertTextRow;
    kernels.packAffineRowsMany = &PackAffineRowsMany;
    kernels.boneBoxesBounds = &BoneBoxesBounds;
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
