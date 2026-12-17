#include "core/simd/SimdBackend.h"

#include <arm_neon.h>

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
        float64x2_t low = vdupq_n_f64(0.0), high = vdupq_n_f64(0.0);
        for (int k = 0; k < 4; ++k)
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
        if (FromZero)
            sum = vaddq_f32(vdupq_n_f32(0.0f), sum);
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

const Backend neonBackend{SimdBackend::Neon, [](const CpuFeatureSet &cpu) { return cpu.neon; }, &Install};
} // namespace Priston::Simd::Detail
