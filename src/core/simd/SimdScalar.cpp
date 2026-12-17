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

bool BoxIntersectsPlanes6(const PlaneSet6 &planes, const float *minimum, const float *maximum)
{
    for (int plane = 0; plane < 6; ++plane)
    {
        float distance = planes.offset[plane];
        for (int component = 0; component < 3; ++component)
            distance += planes.coefficient[component][plane] *
                (planes.selectMaximum[component][plane] ? maximum[component] : minimum[component]);
        if (distance < -0.01f)
            return false;
    }
    return true;
}

void BoxesIntersectPlanes6(const PlaneSet6 &planes, const float *const *bounds, std::size_t count, std::uint8_t *visible)
{
    for (std::size_t box = 0; box < count; ++box)
    {
        const float minimum[3] = {bounds[0][box], bounds[1][box], bounds[2][box]};
        const float maximum[3] = {bounds[3][box], bounds[4][box], bounds[5][box]};
        visible[box] = BoxIntersectsPlanes6(planes, minimum, maximum) ? 1 : 0;
    }
}

bool PackAffineRowsMany(const double *const *matrices, std::size_t count, float *rows)
{
    for (std::size_t index = 0; index < count; ++index)
        if (!PackAffineRows(matrices[index], rows + index * 12))
            return false;
    return true;
}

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

void ConvertTextRow(const std::uint32_t *bgra, std::uint32_t *rgba, std::size_t count, std::size_t *first,
    std::size_t *last)
{
    std::size_t begin = count, end = 0;
    for (std::size_t index = 0; index < count; ++index)
    {
        const std::uint32_t pixel = bgra[index];
        const bool ink = pixel != 0xff000000u;
        rgba[index] = ((pixel & 0xffu) << 16u) | (pixel & 0xff00u) | ((pixel >> 16u) & 0xffu) | (ink ? 0xff000000u : 0u);
        if (ink)
        {
            if (begin == count)
                begin = index;
            end = index + 1;
        }
    }
    *first = begin == count ? 0 : begin;
    *last = begin == count ? 0 : end;
}

} // namespace

void ScalarBgrToRgba(const std::uint8_t *bgr, std::uint8_t *rgba, std::size_t count)
{
    for (std::size_t index = 0; index < count; ++index, bgr += 3, rgba += 4)
    {
        rgba[0] = bgr[2];
        rgba[1] = bgr[1];
        rgba[2] = bgr[0];
        rgba[3] = 255;
    }
}

std::uint32_t ScalarBgraToRgba(const std::uint8_t *bgra, std::uint8_t *rgba, std::size_t count, bool opaque)
{
    std::uint32_t all = 0xff, any = 0;
    for (std::size_t index = 0; index < count; ++index, bgra += 4, rgba += 4)
    {
        all &= bgra[3];
        any |= bgra[3];
        rgba[0] = bgra[2];
        rgba[1] = bgra[1];
        rgba[2] = bgra[0];
        rgba[3] = opaque ? 255 : bgra[3];
    }
    return all | (any << 8u);
}

void ScalarAverageRgbaQuads(const std::uint8_t *top, const std::uint8_t *bottom, std::uint8_t *out, std::size_t count)
{
    for (std::size_t index = 0; index < count; ++index, top += 8, bottom += 8, out += 4)
        for (int channel = 0; channel < 4; ++channel)
            out[channel] = static_cast<std::uint8_t>(
                (top[channel] + top[4 + channel] + bottom[channel] + bottom[4 + channel]) / 4);
}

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
    kernels.boxIntersectsPlanes6 = &BoxIntersectsPlanes6;
    kernels.boxesIntersectPlanes6 = &BoxesIntersectPlanes6;
    kernels.packAffineRowsMany = &PackAffineRowsMany;
    kernels.boneBoxesBounds = &BoneBoxesBounds;
    kernels.convertTextRow = &ConvertTextRow;
    kernels.bgrToRgba = &ScalarBgrToRgba;
    kernels.bgraToRgba = &ScalarBgraToRgba;
    kernels.averageRgbaQuads = &ScalarAverageRgbaQuads;
}
} // namespace Priston::Simd::Detail
