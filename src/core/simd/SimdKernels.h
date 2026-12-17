#pragma once

#include "core/CpuFeatures.h"

#include <cstddef>
#include <cstdint>

namespace Priston::Simd
{
// Six clip planes side by side (lanes 6 and 7 pass every box): a box's corner along each plane's normal is the maximum
// of the components whose coefficient selects it, and the minimum of the others.
struct PlaneSet6
{
    alignas(32) float offset[8];
    alignas(32) float coefficient[3][8];
    alignas(32) std::uint32_t selectMaximum[3][8];
};

// Kernels whose every backend gives the scalar result bit for bit: the scalar order of sums, no fused multiply-add
// (a NaN result only needs to be a NaN: which NaN an operation on two keeps follows an operand order the compiler may
// swap in the scalar code too). Every kernel but the pixel row ones reads all its inputs before it writes its output,
// so out may alias them; a pixel row kernel's output must not overlap its input.
struct Kernels
{
    SimdBackend backend = SimdBackend::Scalar;
    // Column-major 4x4 doubles, each element summed from zero in k order (smLib3d::Multiply).
    void (*multiplyColumnMajor4d)(const double *left, const double *right, double *out) = nullptr;
    // Row-major 4x4 doubles, each element a0*b0 + a1*b1 + a2*b2 + a3*b3 (smDMATRIX).
    void (*multiplyRowMajor4d)(const double *a, const double *b, double *out) = nullptr;
    // Row-major 4x4 floats, each element a0*b0 + a1*b1 + a2*b2 + a3*b3 (the effects' matrix4).
    void (*multiplyRowMajor4f)(const float *a, const float *b, float *out) = nullptr;
    // Row-major 4x4 floats, each element summed from zero (smFMATRIX).
    void (*multiplyRowMajor4fFromZero)(const float *a, const float *b, float *out) = nullptr;
    // Row-major 4x4 fixed point: each product wraps at 32 bits and shifts right arithmetically before the sum
    // (smMATRIX, smEMATRIX).
    void (*multiplyFixed4)(const int *a, const int *b, int *out, int shift) = nullptr;
    // Sixteen floats times scale, truncated toward zero (smMatrixFromFMatrix).
    void (*floatToFixed16)(const float *in, int *out, float scale) = nullptr;
    // Sixteen integers as floats divided by divisor (smFMatrixFromMatrix).
    void (*fixedToFloat16)(const int *in, float *out, float divisor) = nullptr;
    // The first three rows of a column-major 4x4 double matrix as row-major floats (a skinning palette entry); false
    // when a value is not finite or beyond the float range, leaving rows unspecified.
    bool (*packAffineRows)(const double *columnMajor, float *rows) = nullptr;
    // The box a row-major 3x4 float bone transform makes of a bind box: per axis the translation plus the smaller and
    // the larger of each coefficient times the box's bounds, widened by 32 float epsilons of the summed magnitudes and
    // 1/256 (in double); false when a bound is not finite or low exceeds high.
    bool (*boneBoxBounds)(const float *matrix, const float *boxMinimum, const float *boxMaximum, float *low,
        float *high) = nullptr;
    // packAffineRows for count matrices, rows i * 12 for matrix i; false when any value fails the range check.
    bool (*packAffineRowsMany)(const double *const *matrices, std::size_t count, float *rows) = nullptr;
    // boneBoxBounds for count boxes, one per lane: box i's bone transform is palette + bones[i] * 12, its bounds the
    // three arrays of boxMinimum and boxMaximum; its result goes to the three arrays of low and high, and valid[i]
    // becomes 1 when it is finite and ordered, else 0.
    void (*boneBoxesBounds)(const float *palette, const std::uint32_t *bones, const float *const *boxMinimum,
        const float *const *boxMaximum, std::size_t count, float *const *low, float *const *high,
        std::uint8_t *valid) = nullptr;
    // A row of a GDI text bitmap (BGRA) as RGBA: the background sentinel 0xff000000 becomes transparent black, any
    // other pixel opaque with red and blue swapped; first and last become the first inked pixel and one past the last
    // (equal when the row has no ink).
    void (*convertTextRow)(const std::uint32_t *bgra, std::uint32_t *rgba, std::size_t count, std::size_t *first,
        std::size_t *last) = nullptr;
    // A row of count 24-bit BGR pixels as RGBA, opaque.
    void (*bgrToRgba)(const std::uint8_t *bgr, std::uint8_t *rgba, std::size_t count) = nullptr;
    // A row of count 32-bit BGRA pixels as RGBA, keeping alpha or, when opaque, making it 255. Returns the source
    // alphas ANDed in bits 0-7 and ORed in bits 8-15 (0x00ff for no pixels).
    std::uint32_t (*bgraToRgba)(const std::uint8_t *bgra, std::uint8_t *rgba, std::size_t count, bool opaque) = nullptr;
    // A mip row: out's count RGBA pixels, pixel i the truncated mean per channel of pixels 2i and 2i + 1 of the top
    // and bottom source rows.
    void (*averageRgbaQuads)(const std::uint8_t *top, const std::uint8_t *bottom, std::uint8_t *out,
        std::size_t count) = nullptr;
    // Whether a box reaches every plane: per plane offset + c0 * x + c1 * y + c2 * z (in that order, x, y and z the
    // box's selected corner) is at least -0.01.
    bool (*boxIntersectsPlanes6)(const PlaneSet6 &planes, const float *minimum, const float *maximum) = nullptr;
    // The same test for count boxes, one per lane: bounds holds six arrays (minimum x, y, z, maximum x, y, z); visible[i]
    // becomes 1 when box i reaches every plane, else 0.
    void (*boxesIntersectPlanes6)(const PlaneSet6 &planes, const float *const *bounds, std::size_t count,
        std::uint8_t *visible) = nullptr;
};

// The kernels for this CPU, chosen once (InitializeCpuFeatures chooses them at startup): each backend this executable
// carries and the CPU supports, from the narrowest to the widest, replaces the kernels it has.
const Kernels &Active();
// The kernels up to a backend, as Active would choose them on a CPU whose widest backend it is; false when this
// executable or this CPU lacks it.
bool KernelsFor(SimdBackend backend, Kernels &kernels);
} // namespace Priston::Simd
