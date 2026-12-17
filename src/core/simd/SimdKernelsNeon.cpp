#include "core/simd/SimdBackend.h"

#include <arm_neon.h>

#include <cmath>

namespace Priston::Simd::Detail
{
namespace
{
void MultiplyColumnMajor4d(const double *left, const double *right, double *out)
{
    float64x2_t columns[4][2];
    for (int k = 0; k < 4; ++k)
    {
        columns[k][0] = vld1q_f64(left + k * 4);
        columns[k][1] = vld1q_f64(left + k * 4 + 2);
    }
    float64x2_t result[4][2];
    for (int column = 0; column < 4; ++column)
    {
        // Summed from zero as the scalar sum is: 0 + x, spelled so the compiler cannot drop it, makes a zero product +0.
        const float64x2_t first = vdupq_n_f64(right[column * 4]);
        float64x2_t low = vmulq_f64(columns[0][0], first), high = vmulq_f64(columns[0][1], first);
        low = vbslq_f64(vceqzq_f64(low), vdupq_n_f64(0.0), low);
        high = vbslq_f64(vceqzq_f64(high), vdupq_n_f64(0.0), high);
        for (int k = 1; k < 4; ++k)
        {
            const float64x2_t factor = vdupq_n_f64(right[column * 4 + k]);
            low = vaddq_f64(low, vmulq_f64(columns[k][0], factor));
            high = vaddq_f64(high, vmulq_f64(columns[k][1], factor));
        }
        result[column][0] = low;
        result[column][1] = high;
    }
    for (int column = 0; column < 4; ++column)
    {
        vst1q_f64(out + column * 4, result[column][0]);
        vst1q_f64(out + column * 4 + 2, result[column][1]);
    }
}

void MultiplyRowMajor4d(const double *a, const double *b, double *out)
{
    float64x2_t rows[4][2];
    for (int k = 0; k < 4; ++k)
    {
        rows[k][0] = vld1q_f64(b + k * 4);
        rows[k][1] = vld1q_f64(b + k * 4 + 2);
    }
    float64x2_t result[4][2];
    for (int row = 0; row < 4; ++row)
    {
        float64x2_t low = vmulq_f64(vdupq_n_f64(a[row * 4]), rows[0][0]);
        float64x2_t high = vmulq_f64(vdupq_n_f64(a[row * 4]), rows[0][1]);
        for (int k = 1; k < 4; ++k)
        {
            const float64x2_t factor = vdupq_n_f64(a[row * 4 + k]);
            low = vaddq_f64(low, vmulq_f64(factor, rows[k][0]));
            high = vaddq_f64(high, vmulq_f64(factor, rows[k][1]));
        }
        result[row][0] = low;
        result[row][1] = high;
    }
    for (int row = 0; row < 4; ++row)
    {
        vst1q_f64(out + row * 4, result[row][0]);
        vst1q_f64(out + row * 4 + 2, result[row][1]);
    }
}

template <bool FromZero>
void MultiplyRowMajor4f(const float *a, const float *b, float *out)
{
    const float32x4_t rows[4] = {vld1q_f32(b), vld1q_f32(b + 4), vld1q_f32(b + 8), vld1q_f32(b + 12)};
    float32x4_t result[4];
    for (int row = 0; row < 4; ++row)
    {
        float32x4_t sum = vmulq_f32(vdupq_n_f32(a[row * 4]), rows[0]);
        // 0 + x, spelled so the compiler cannot drop it: a zero product becomes +0.
        if (FromZero)
            sum = vbslq_f32(vceqzq_f32(sum), vdupq_n_f32(0.0f), sum);
        for (int k = 1; k < 4; ++k)
            sum = vaddq_f32(sum, vmulq_f32(vdupq_n_f32(a[row * 4 + k]), rows[k]));
        result[row] = sum;
    }
    for (int row = 0; row < 4; ++row)
        vst1q_f32(out + row * 4, result[row]);
}

void MultiplyFixed4(const int *a, const int *b, int *out, int shift)
{
    const int32x4_t right = vdupq_n_s32(-shift);
    const int32x4_t rows[4] = {vld1q_s32(b), vld1q_s32(b + 4), vld1q_s32(b + 8), vld1q_s32(b + 12)};
    int32x4_t result[4];
    for (int row = 0; row < 4; ++row)
    {
        int32x4_t products[4];
        for (int k = 0; k < 4; ++k)
            products[k] = vshlq_s32(vmulq_s32(vdupq_n_s32(a[row * 4 + k]), rows[k]), right);
        result[row] = vaddq_s32(vaddq_s32(vaddq_s32(products[0], products[1]), products[2]), products[3]);
    }
    for (int row = 0; row < 4; ++row)
        vst1q_s32(out + row * 4, result[row]);
}

void FloatToFixed16(const float *in, int *out, float scale)
{
    const float32x4_t factor = vdupq_n_f32(scale);
    int32x4_t result[4];
    for (int index = 0; index < 4; ++index)
        result[index] = vcvtq_s32_f32(vmulq_f32(vld1q_f32(in + index * 4), factor));
    for (int index = 0; index < 4; ++index)
        vst1q_s32(out + index * 4, result[index]);
}

void FixedToFloat16(const int *in, float *out, float divisor)
{
    const float32x4_t factor = vdupq_n_f32(divisor);
    float32x4_t result[4];
    for (int index = 0; index < 4; ++index)
        result[index] = vdivq_f32(vcvtq_f32_s32(vld1q_s32(in + index * 4)), factor);
    for (int index = 0; index < 4; ++index)
        vst1q_f32(out + index * 4, result[index]);
}

bool PackAffineRows(const double *columnMajor, float *rows)
{
    float64x2_t columns[4][2];
    for (int k = 0; k < 4; ++k)
    {
        columns[k][0] = vld1q_f64(columnMajor + k * 4);
        columns[k][1] = vld1q_f64(columnMajor + k * 4 + 2);
    }
    const float64x2_t values[6] = {vzip1q_f64(columns[0][0], columns[1][0]), vzip1q_f64(columns[2][0], columns[3][0]),
        vzip2q_f64(columns[0][0], columns[1][0]), vzip2q_f64(columns[2][0], columns[3][0]),
        vzip1q_f64(columns[0][1], columns[1][1]), vzip1q_f64(columns[2][1], columns[3][1])};
    const float64x2_t limit = vdupq_n_f64(3.4028234663852886e38);
    uint64x2_t valid = vdupq_n_u64(~0ull);
    for (const float64x2_t value : values)
        valid = vandq_u64(valid, vcleq_f64(vabsq_f64(value), limit));
    if (vgetq_lane_u64(valid, 0) == 0 || vgetq_lane_u64(valid, 1) == 0)
        return false;
    for (int row = 0; row < 3; ++row)
        vst1q_f32(rows + row * 4, vcombine_f32(vcvt_f32_f64(values[row * 2]), vcvt_f32_f64(values[row * 2 + 1])));
    return true;
}

bool BoneBoxBounds(const float *matrix, const float *boxMinimum, const float *boxMaximum, float *low, float *high)
{
    const int axes[2][2] = {{0, 1}, {2, 2}};
    for (int pair = 0; pair < 2; ++pair)
    {
        const int first = axes[pair][0], second = axes[pair][1];
        const double translation[2] = {matrix[first * 4 + 3], matrix[second * 4 + 3]};
        float64x2_t minimum = vld1q_f64(translation);
        float64x2_t maximum = minimum;
        float64x2_t magnitude = vabsq_f64(minimum);
        for (int component = 0; component < 3; ++component)
        {
            const double values[2] = {matrix[first * 4 + component], matrix[second * 4 + component]};
            const float64x2_t coefficient = vld1q_f64(values);
            const float64x2_t a = vmulq_f64(coefficient, vdupq_n_f64(boxMinimum[component]));
            const float64x2_t b = vmulq_f64(coefficient, vdupq_n_f64(boxMaximum[component]));
            // std::min(a, b) is b < a ? b : a, and std::max(a, b) is a < b ? b : a.
            minimum = vaddq_f64(minimum, vbslq_f64(vcltq_f64(b, a), b, a));
            maximum = vaddq_f64(maximum, vbslq_f64(vcltq_f64(a, b), b, a));
            const float64x2_t absA = vabsq_f64(a), absB = vabsq_f64(b);
            magnitude = vaddq_f64(magnitude, vbslq_f64(vcltq_f64(absA, absB), absB, absA));
        }
        const float64x2_t margin = vaddq_f64(vmulq_f64(magnitude, vdupq_n_f64(32.0 * 1.1920928955078125e-07)),
            vdupq_n_f64(1.0 / 256.0));
        float lows[2], highs[2];
        vst1_f32(lows, vcvt_f32_f64(vsubq_f64(minimum, margin)));
        vst1_f32(highs, vcvt_f32_f64(vaddq_f64(maximum, margin)));
        const int count = pair == 0 ? 2 : 1;
        for (int lane = 0; lane < count; ++lane)
        {
            const float lowValue = lows[lane], highValue = highs[lane];
            if (!(std::abs(lowValue) <= 3.40282347e38f) || !(std::abs(highValue) <= 3.40282347e38f) || lowValue > highValue)
                return false;
            low[axes[pair][lane]] = lowValue;
            high[axes[pair][lane]] = highValue;
        }
    }
    return true;
}

bool BoxIntersectsPlanes6(const PlaneSet6 &planes, const float *minimum, const float *maximum)
{
    const float32x4_t threshold = vdupq_n_f32(-0.01f);
    uint32x4_t outside = vdupq_n_u32(0);
    for (int half = 0; half < 2; ++half)
    {
        float32x4_t distance = vld1q_f32(planes.offset + half * 4);
        for (int component = 0; component < 3; ++component)
        {
            const float32x4_t corner = vbslq_f32(vld1q_u32(planes.selectMaximum[component] + half * 4),
                vdupq_n_f32(maximum[component]), vdupq_n_f32(minimum[component]));
            distance = vaddq_f32(distance, vmulq_f32(vld1q_f32(planes.coefficient[component] + half * 4), corner));
        }
        outside = vorrq_u32(outside, vcltq_f32(distance, threshold));
    }
    return vmaxvq_u32(outside) == 0;
}

void BoxesIntersectPlanes6(const PlaneSet6 &planes, const float *const *bounds, std::size_t count, std::uint8_t *visible)
{
    const float32x4_t threshold = vdupq_n_f32(-0.01f);
    std::size_t box = 0;
    for (; box + 4 <= count; box += 4)
    {
        uint32x4_t outside = vdupq_n_u32(0);
        for (int plane = 0; plane < 6; ++plane)
        {
            float32x4_t distance = vdupq_n_f32(planes.offset[plane]);
            for (int component = 0; component < 3; ++component)
            {
                const float *corner = bounds[(planes.selectMaximum[component][plane] ? 3 : 0) + component];
                distance = vaddq_f32(distance,
                    vmulq_f32(vdupq_n_f32(planes.coefficient[component][plane]), vld1q_f32(corner + box)));
            }
            outside = vorrq_u32(outside, vcltq_f32(distance, threshold));
        }
        std::uint32_t lanes[4];
        vst1q_u32(lanes, outside);
        for (int lane = 0; lane < 4; ++lane)
            visible[box + lane] = lanes[lane] ? 0 : 1;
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

// Box after box through the one-box entry (as on AVX2, where gathering the bones' coefficients did not pay).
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

// Four pixels per register; a table lookup swaps red and blue.
void ConvertTextRow(const std::uint32_t *bgra, std::uint32_t *rgba, std::size_t count, std::size_t *first,
    std::size_t *last)
{
    const uint32x4_t sentinel = vdupq_n_u32(0xff000000u);
    const std::uint8_t order[16] = {2, 1, 0, 255, 6, 5, 4, 255, 10, 9, 8, 255, 14, 13, 12, 255};
    const uint8x16_t swap = vld1q_u8(order);
    std::size_t begin = 0, end = 0, index = 0;
    bool found = false;
    for (; index + 4 <= count; index += 4)
    {
        const uint32x4_t pixel = vld1q_u32(bgra + index);
        const uint32x4_t background = vceqq_u32(pixel, sentinel);
        const uint32x4_t color = vreinterpretq_u32_u8(vqtbl1q_u8(vreinterpretq_u8_u32(pixel), swap));
        vst1q_u32(rgba + index, vorrq_u32(color, vbicq_u32(sentinel, background)));
        std::uint32_t lanes[4];
        vst1q_u32(lanes, background);
        for (int lane = 0; lane < 4; ++lane)
            if (!lanes[lane])
            {
                if (!found)
                {
                    begin = index + lane;
                    found = true;
                }
                end = index + lane + 1;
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

// Sixteen pixels a step, their channels split by the interleaved loads and joined again by the interleaved stores.
void BgrToRgba(const std::uint8_t *bgr, std::uint8_t *rgba, std::size_t count)
{
    std::size_t index = 0;
    for (; index + 16 <= count; index += 16)
    {
        const uint8x16x3_t source = vld3q_u8(bgr + index * 3);
        const uint8x16x4_t target{{source.val[2], source.val[1], source.val[0], vdupq_n_u8(255)}};
        vst4q_u8(rgba + index * 4, target);
    }
    ScalarBgrToRgba(bgr + index * 3, rgba + index * 4, count - index);
}

std::uint32_t BgraToRgba(const std::uint8_t *bgra, std::uint8_t *rgba, std::size_t count, bool opaque)
{
    uint8x16_t all = vdupq_n_u8(255), any = vdupq_n_u8(0);
    std::size_t index = 0;
    for (; index + 16 <= count; index += 16)
    {
        const uint8x16x4_t source = vld4q_u8(bgra + index * 4);
        all = vandq_u8(all, source.val[3]);
        any = vorrq_u8(any, source.val[3]);
        const uint8x16x4_t target{{source.val[2], source.val[1], source.val[0], opaque ? vdupq_n_u8(255) : source.val[3]}};
        vst4q_u8(rgba + index * 4, target);
    }
    std::uint64_t allBytes = vget_lane_u64(vreinterpret_u64_u8(vand_u8(vget_low_u8(all), vget_high_u8(all))), 0);
    std::uint64_t anyBytes = vget_lane_u64(vreinterpret_u64_u8(vorr_u8(vget_low_u8(any), vget_high_u8(any))), 0);
    for (const unsigned shift : {32u, 16u, 8u})
    {
        allBytes &= allBytes >> shift;
        anyBytes |= anyBytes >> shift;
    }
    const std::uint32_t tail = ScalarBgraToRgba(bgra + index * 4, rgba + index * 4, count - index, opaque);
    return (static_cast<std::uint32_t>(allBytes) & tail & 0xffu) |
        ((static_cast<std::uint32_t>(anyBytes & 0xffu) << 8u) | (tail & 0xff00u));
}

// Sixteen source pixels of each row a step: per channel the pairs added and widened, both rows summed, halved twice.
void AverageRgbaQuads(const std::uint8_t *top, const std::uint8_t *bottom, std::uint8_t *out, std::size_t count)
{
    std::size_t index = 0;
    for (; index + 8 <= count; index += 8)
    {
        const uint8x16x4_t upper = vld4q_u8(top + index * 8), lower = vld4q_u8(bottom + index * 8);
        uint8x8x4_t target;
        for (int channel = 0; channel < 4; ++channel)
            target.val[channel] = vshrn_n_u16(vpadalq_u8(vpaddlq_u8(upper.val[channel]), lower.val[channel]), 2);
        vst4_u8(out + index * 4, target);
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

const Backend neonBackend{SimdBackend::Neon, [](const CpuFeatureSet &cpu) { return cpu.neon; }, &Install};
} // namespace Priston::Simd::Detail
