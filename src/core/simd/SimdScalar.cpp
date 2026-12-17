#include "core/simd/SimdBackend.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace Priston::Simd::Detail
{
namespace
{
void MultiplyColumnMajor4d(const double *left, const double *right, double *out)
{
    double result[16];
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
        {
            double sum = 0;
            for (int k = 0; k < 4; ++k)
                sum += left[k * 4 + row] * right[column * 4 + k];
            result[column * 4 + row] = sum;
        }
    std::memcpy(out, result, sizeof(result));
}

void MultiplyRowMajor4d(const double *a, const double *b, double *out)
{
    double result[16];
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            result[row * 4 + column] = a[row * 4 + 0] * b[column + 0] + a[row * 4 + 1] * b[column + 4] +
                a[row * 4 + 2] * b[column + 8] + a[row * 4 + 3] * b[column + 12];
    std::memcpy(out, result, sizeof(result));
}

void MultiplyRowMajor4f(const float *a, const float *b, float *out)
{
    float result[16];
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            result[row * 4 + column] = a[row * 4 + 0] * b[column + 0] + a[row * 4 + 1] * b[column + 4] +
                a[row * 4 + 2] * b[column + 8] + a[row * 4 + 3] * b[column + 12];
    std::memcpy(out, result, sizeof(result));
}

void MultiplyRowMajor4fFromZero(const float *a, const float *b, float *out)
{
    float result[16] = {};
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            for (int k = 0; k < 4; ++k)
                result[row * 4 + column] += a[row * 4 + k] * b[k * 4 + column];
    std::memcpy(out, result, sizeof(result));
}

int WrappedProduct(int a, int b)
{
    return static_cast<int>(static_cast<unsigned int>(a) * static_cast<unsigned int>(b));
}

void MultiplyFixed4(const int *a, const int *b, int *out, int shift)
{
    int result[16];
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            result[row * 4 + column] = (WrappedProduct(a[row * 4 + 0], b[column + 0]) >> shift) +
                (WrappedProduct(a[row * 4 + 1], b[column + 4]) >> shift) +
                (WrappedProduct(a[row * 4 + 2], b[column + 8]) >> shift) +
                (WrappedProduct(a[row * 4 + 3], b[column + 12]) >> shift);
    std::memcpy(out, result, sizeof(result));
}

void FloatToFixed16(const float *in, int *out, float scale)
{
    for (int index = 0; index < 16; ++index)
        out[index] = static_cast<int>(in[index] * scale);
}

void FixedToFloat16(const int *in, float *out, float divisor)
{
    for (int index = 0; index < 16; ++index)
        out[index] = static_cast<float>(in[index]) / divisor;
}

bool PackAffineRows(const double *columnMajor, float *rows)
{
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 4; ++column)
        {
            const double value = columnMajor[column * 4 + row];
            if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max())
                return false;
            rows[row * 4 + column] = static_cast<float>(value);
        }
    return true;
}

bool BoneBoxBounds(const float *matrix, const float *boxMinimum, const float *boxMaximum, float *low, float *high)
{
    for (int axis = 0; axis < 3; ++axis)
    {
        double minimum = matrix[axis * 4 + 3], maximum = minimum;
        double magnitude = std::abs(minimum);
        for (int component = 0; component < 3; ++component)
        {
            const double coefficient = matrix[axis * 4 + component];
            const double a = coefficient * boxMinimum[component];
            const double b = coefficient * boxMaximum[component];
            minimum += std::min(a, b);
            maximum += std::max(a, b);
            magnitude += std::max(std::abs(a), std::abs(b));
        }
        const double margin = magnitude * (32.0 * std::numeric_limits<float>::epsilon()) + 1.0 / 256.0;
        low[axis] = static_cast<float>(minimum - margin);
        high[axis] = static_cast<float>(maximum + margin);
        if (!std::isfinite(low[axis]) || !std::isfinite(high[axis]) || low[axis] > high[axis])
            return false;
    }
    return true;
}
} // namespace

void InstallScalar(Kernels &kernels)
{
    kernels.multiplyColumnMajor4d = &MultiplyColumnMajor4d;
    kernels.multiplyRowMajor4d = &MultiplyRowMajor4d;
    kernels.multiplyRowMajor4f = &MultiplyRowMajor4f;
    kernels.multiplyRowMajor4fFromZero = &MultiplyRowMajor4fFromZero;
    kernels.multiplyFixed4 = &MultiplyFixed4;
    kernels.floatToFixed16 = &FloatToFixed16;
    kernels.fixedToFloat16 = &FixedToFloat16;
    kernels.packAffineRows = &PackAffineRows;
    kernels.boneBoxBounds = &BoneBoxBounds;
}
} // namespace Priston::Simd::Detail
