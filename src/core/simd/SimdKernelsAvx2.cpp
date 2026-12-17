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
        // Summed from zero as the scalar sum is: 0 + x, spelled so the compiler cannot drop it, makes a zero product +0.
        __m256d sum = _mm256_mul_pd(columns[0], _mm256_set1_pd(right[column * 4]));
        sum = _mm256_andnot_pd(_mm256_and_pd(_mm256_cmp_pd(sum, _mm256_setzero_pd(), _CMP_EQ_OQ), _mm256_set1_pd(-0.0)), sum);
        for (int k = 1; k < 4; ++k)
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
        // 0 + x, spelled so the compiler cannot drop it: a zero product becomes +0.
        if (FromZero)
            sum = _mm256_andnot_ps(_mm256_and_ps(_mm256_cmp_ps(sum, _mm256_setzero_ps(), _CMP_EQ_OQ), _mm256_set1_ps(-0.0f)), sum);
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

bool PackAffineRows(const double *columnMajor, float *rows)
{
    const __m256d c0 = _mm256_loadu_pd(columnMajor), c1 = _mm256_loadu_pd(columnMajor + 4);
    const __m256d c2 = _mm256_loadu_pd(columnMajor + 8), c3 = _mm256_loadu_pd(columnMajor + 12);
    const __m256d t0 = _mm256_unpacklo_pd(c0, c1), t1 = _mm256_unpackhi_pd(c0, c1);
    const __m256d t2 = _mm256_unpacklo_pd(c2, c3), t3 = _mm256_unpackhi_pd(c2, c3);
    const __m256d values[3] = {_mm256_permute2f128_pd(t0, t2, 0x20), _mm256_permute2f128_pd(t1, t3, 0x20),
        _mm256_permute2f128_pd(t0, t2, 0x31)};
    const __m256d sign = _mm256_set1_pd(-0.0);
    const __m256d limit = _mm256_set1_pd(3.4028234663852886e38);
    int valid = 0xf;
    for (const __m256d value : values)
        valid &= _mm256_movemask_pd(_mm256_cmp_pd(_mm256_andnot_pd(sign, value), limit, _CMP_LE_OQ));
    if (valid != 0xf)
        return false;
    for (int row = 0; row < 3; ++row)
        _mm_storeu_ps(rows + row * 4, _mm256_cvtpd_ps(values[row]));
    return true;
}

// The three axes in one register (the fourth lane repeats axis 2).
bool BoneBoxBounds(const float *matrix, const float *boxMinimum, const float *boxMaximum, float *low, float *high)
{
    const __m256d sign = _mm256_set1_pd(-0.0);
    __m256d minimum = _mm256_set_pd(matrix[11], matrix[11], matrix[7], matrix[3]);
    __m256d maximum = minimum;
    __m256d magnitude = _mm256_andnot_pd(sign, minimum);
    for (int component = 0; component < 3; ++component)
    {
        const __m256d coefficient = _mm256_set_pd(matrix[8 + component], matrix[8 + component], matrix[4 + component],
            matrix[component]);
        const __m256d a = _mm256_mul_pd(coefficient, _mm256_set1_pd(boxMinimum[component]));
        const __m256d b = _mm256_mul_pd(coefficient, _mm256_set1_pd(boxMaximum[component]));
        minimum = _mm256_add_pd(minimum, _mm256_min_pd(b, a));
        maximum = _mm256_add_pd(maximum, _mm256_max_pd(b, a));
        magnitude = _mm256_add_pd(magnitude, _mm256_max_pd(_mm256_andnot_pd(sign, b), _mm256_andnot_pd(sign, a)));
    }
    const __m256d margin = _mm256_add_pd(_mm256_mul_pd(magnitude, _mm256_set1_pd(32.0 * 1.1920928955078125e-07)),
        _mm256_set1_pd(1.0 / 256.0));
    const __m128 lows = _mm256_cvtpd_ps(_mm256_sub_pd(minimum, margin));
    const __m128 highs = _mm256_cvtpd_ps(_mm256_add_pd(maximum, margin));
    const __m128 limit = _mm_set1_ps(3.40282347e38f);
    const __m128 fine = _mm_and_ps(_mm_and_ps(_mm_cmple_ps(_mm_andnot_ps(_mm_set1_ps(-0.0f), lows), limit),
        _mm_cmple_ps(_mm_andnot_ps(_mm_set1_ps(-0.0f), highs), limit)), _mm_cmple_ps(lows, highs));
    if ((_mm_movemask_ps(fine) & 7) != 7)
        return false;
    float lowValues[4], highValues[4];
    _mm_storeu_ps(lowValues, lows);
    _mm_storeu_ps(highValues, highs);
    for (int axis = 0; axis < 3; ++axis)
    {
        low[axis] = lowValues[axis];
        high[axis] = highValues[axis];
    }
    return true;
}

bool BoxIntersectsPlanes6(const PlaneSet6 &planes, const float *minimum, const float *maximum)
{
    __m256 distance = _mm256_load_ps(planes.offset);
    for (int component = 0; component < 3; ++component)
    {
        const __m256 select = _mm256_castsi256_ps(
            _mm256_load_si256(reinterpret_cast<const __m256i *>(planes.selectMaximum[component])));
        const __m256 corner = _mm256_blendv_ps(_mm256_set1_ps(minimum[component]), _mm256_set1_ps(maximum[component]),
            select);
        distance = _mm256_add_ps(distance, _mm256_mul_ps(_mm256_load_ps(planes.coefficient[component]), corner));
    }
    return _mm256_movemask_ps(_mm256_cmp_ps(distance, _mm256_set1_ps(-0.01f), _CMP_LT_OQ)) == 0;
}

// Eight boxes per register, one per lane.
void BoxesIntersectPlanes6(const PlaneSet6 &planes, const float *const *bounds, std::size_t count, std::uint8_t *visible)
{
    const __m256 threshold = _mm256_set1_ps(-0.01f);
    std::size_t box = 0;
    for (; box + 8 <= count; box += 8)
    {
        __m256 outside = _mm256_setzero_ps();
        for (int plane = 0; plane < 6; ++plane)
        {
            __m256 distance = _mm256_set1_ps(planes.offset[plane]);
            for (int component = 0; component < 3; ++component)
            {
                const float *corner = bounds[(planes.selectMaximum[component][plane] ? 3 : 0) + component];
                distance = _mm256_add_ps(distance,
                    _mm256_mul_ps(_mm256_set1_ps(planes.coefficient[component][plane]), _mm256_loadu_ps(corner + box)));
            }
            outside = _mm256_or_ps(outside, _mm256_cmp_ps(distance, threshold, _CMP_LT_OQ));
        }
        const int mask = _mm256_movemask_ps(outside);
        for (int lane = 0; lane < 8; ++lane)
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

bool PackAffineRowsMany(const double *const *matrices, std::size_t count, float *rows)
{
    for (std::size_t index = 0; index < count; ++index)
        if (!PackAffineRows(matrices[index], rows + index * 12))
            return false;
    return true;
}

// Box after box through the one-box entry: gathering each lane's bone coefficients cost more than it saved here
// (15.3 against 11.9 ns a box).
void BoneBoxesBounds(const float *palette, const std::uint32_t *bones, const float *const *boxMinimum,
    const float *const *boxMaximum, std::size_t count, float *const *low, float *const *high, std::uint8_t *valid)
{
    for (std::size_t box = 0; box < count; ++box)
    {
        const float minimum[3] = {boxMinimum[0][box], boxMinimum[1][box], boxMinimum[2][box]};
        const float maximum[3] = {boxMaximum[0][box], boxMaximum[1][box], boxMaximum[2][box]};
        float lows[3] = {}, highs[3] = {};
        valid[box] = BoneBoxBounds(palette + std::size_t(bones[box]) * 12, minimum, maximum, lows, highs) ? 1 : 0;
        for (int axis = 0; axis < 3; ++axis)
        {
            low[axis][box] = lows[axis];
            high[axis][box] = highs[axis];
        }
    }
}

// Eight pixels per register; a byte shuffle swaps red and blue.
void ConvertTextRow(const std::uint32_t *bgra, std::uint32_t *rgba, std::size_t count, std::size_t *first,
    std::size_t *last)
{
    const __m256i sentinel = _mm256_set1_epi32(static_cast<int>(0xff000000u));
    const __m256i swap = _mm256_setr_epi8(2, 1, 0, -128, 6, 5, 4, -128, 10, 9, 8, -128, 14, 13, 12, -128,
        2, 1, 0, -128, 6, 5, 4, -128, 10, 9, 8, -128, 14, 13, 12, -128);
    std::size_t begin = 0, end = 0, index = 0;
    bool found = false;
    for (; index + 8 <= count; index += 8)
    {
        const __m256i pixel = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(bgra + index));
        const __m256i background = _mm256_cmpeq_epi32(pixel, sentinel);
        _mm256_storeu_si256(reinterpret_cast<__m256i *>(rgba + index),
            _mm256_or_si256(_mm256_shuffle_epi8(pixel, swap), _mm256_andnot_si256(background, sentinel)));
        const unsigned ink = ~static_cast<unsigned>(_mm256_movemask_ps(_mm256_castsi256_ps(background))) & 0xffu;
        if (ink)
        {
            if (!found)
            {
                begin = index + static_cast<std::size_t>(LowestBit(ink));
                found = true;
            }
            end = index + static_cast<std::size_t>(HighestBit(ink, 8)) + 1;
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

// Sixteen pixels a step: the four groups of four realigned as on SSE4.1, shuffled to RGBA two groups at a time.
void BgrToRgba(const std::uint8_t *bgr, std::uint8_t *rgba, std::size_t count)
{
    const __m256i order = _mm256_setr_epi8(2, 1, 0, -128, 5, 4, 3, -128, 8, 7, 6, -128, 11, 10, 9, -128,
        2, 1, 0, -128, 5, 4, 3, -128, 8, 7, 6, -128, 11, 10, 9, -128);
    const __m256i alpha = _mm256_set1_epi32(static_cast<int>(0xff000000u));
    std::size_t index = 0;
    for (; index + 16 <= count; index += 16)
    {
        const __m128i *source = reinterpret_cast<const __m128i *>(bgr + index * 3);
        const __m128i a = _mm_loadu_si128(source), b = _mm_loadu_si128(source + 1), c = _mm_loadu_si128(source + 2);
        const __m256i low = _mm256_set_m128i(_mm_alignr_epi8(b, a, 12), a);
        const __m256i high = _mm256_set_m128i(_mm_srli_si128(c, 4), _mm_alignr_epi8(c, b, 8));
        __m256i *target = reinterpret_cast<__m256i *>(rgba + index * 4);
        _mm256_storeu_si256(target, _mm256_or_si256(_mm256_shuffle_epi8(low, order), alpha));
        _mm256_storeu_si256(target + 1, _mm256_or_si256(_mm256_shuffle_epi8(high, order), alpha));
    }
    ScalarBgrToRgba(bgr + index * 3, rgba + index * 4, count - index);
}

std::uint32_t BgraToRgba(const std::uint8_t *bgra, std::uint8_t *rgba, std::size_t count, bool opaque)
{
    const __m256i order = _mm256_setr_epi8(2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15,
        2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15);
    const __m256i alpha = _mm256_set1_epi32(opaque ? static_cast<int>(0xff000000u) : 0);
    __m256i all = _mm256_set1_epi32(-1), any = _mm256_setzero_si256();
    std::size_t index = 0;
    for (; index + 8 <= count; index += 8)
    {
        const __m256i pixels = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(bgra + index * 4));
        all = _mm256_and_si256(all, pixels);
        any = _mm256_or_si256(any, pixels);
        _mm256_storeu_si256(reinterpret_cast<__m256i *>(rgba + index * 4),
            _mm256_or_si256(_mm256_shuffle_epi8(pixels, order), alpha));
    }
    __m128i allLanes = _mm_and_si128(_mm256_castsi256_si128(all), _mm256_extracti128_si256(all, 1));
    __m128i anyLanes = _mm_or_si128(_mm256_castsi256_si128(any), _mm256_extracti128_si256(any, 1));
    allLanes = _mm_and_si128(allLanes, _mm_shuffle_epi32(allLanes, _MM_SHUFFLE(1, 0, 3, 2)));
    allLanes = _mm_and_si128(allLanes, _mm_shuffle_epi32(allLanes, _MM_SHUFFLE(2, 3, 0, 1)));
    anyLanes = _mm_or_si128(anyLanes, _mm_shuffle_epi32(anyLanes, _MM_SHUFFLE(1, 0, 3, 2)));
    anyLanes = _mm_or_si128(anyLanes, _mm_shuffle_epi32(anyLanes, _MM_SHUFFLE(2, 3, 0, 1)));
    const std::uint32_t tail = ScalarBgraToRgba(bgra + index * 4, rgba + index * 4, count - index, opaque);
    return ((static_cast<std::uint32_t>(_mm_cvtsi128_si32(allLanes)) >> 24u) & tail & 0xffu) |
        (((static_cast<std::uint32_t>(_mm_cvtsi128_si32(anyLanes)) >> 24u) << 8u) | (tail & 0xff00u));
}

// Eight output pixels a step. The rows' sums come out of the in-lane unpacks as o0 o2 o4 o6 | o1 o3 o5 o7, which one
// permute puts in order.
void AverageRgbaQuads(const std::uint8_t *top, const std::uint8_t *bottom, std::uint8_t *out, std::size_t count)
{
    const __m256i order = _mm256_setr_epi32(0, 4, 1, 5, 2, 6, 3, 7);
    std::size_t index = 0;
    for (; index + 8 <= count; index += 8)
    {
        const auto rows = [index, top, bottom](int quarter) {
            const auto load = [index, quarter](const std::uint8_t *row) {
                return _mm256_cvtepu8_epi16(_mm_loadu_si128(reinterpret_cast<const __m128i *>(row + index * 8 + quarter * 16)));
            };
            return _mm256_add_epi16(load(top), load(bottom));
        };
        const __m256i rows0 = rows(0), rows1 = rows(1), rows2 = rows(2), rows3 = rows(3);
        const __m256i first = _mm256_add_epi16(_mm256_unpacklo_epi64(rows0, rows1), _mm256_unpackhi_epi64(rows0, rows1));
        const __m256i second = _mm256_add_epi16(_mm256_unpacklo_epi64(rows2, rows3), _mm256_unpackhi_epi64(rows2, rows3));
        const __m256i packed = _mm256_packus_epi16(_mm256_srli_epi16(first, 2), _mm256_srli_epi16(second, 2));
        _mm256_storeu_si256(reinterpret_cast<__m256i *>(out + index * 4), _mm256_permutevar8x32_epi32(packed, order));
    }
    ScalarAverageRgbaQuads(top + index * 8, bottom + index * 8, out + index * 4, count - index);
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
    kernels.boxIntersectsPlanes6 = &BoxIntersectsPlanes6;
    kernels.packAffineRows = &PackAffineRows;
    kernels.boneBoxBounds = &BoneBoxBounds;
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
