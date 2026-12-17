#include "core/simd/SimdBackend.h"

#include <smmintrin.h>

namespace Priston::Simd::Detail
{
namespace
{
void MultiplyFixed4(const int *a, const int *b, int *out, int shift)
{
    // Each lane is an output column: the 32-bit product wraps and shifts before the sum, as the scalar code does.
    const __m128i count = _mm_cvtsi32_si128(shift);
    const __m128i rows[4] = {_mm_loadu_si128(reinterpret_cast<const __m128i *>(b)),
        _mm_loadu_si128(reinterpret_cast<const __m128i *>(b + 4)),
        _mm_loadu_si128(reinterpret_cast<const __m128i *>(b + 8)),
        _mm_loadu_si128(reinterpret_cast<const __m128i *>(b + 12))};
    __m128i result[4];
    for (int row = 0; row < 4; ++row)
    {
        __m128i products[4];
        for (int k = 0; k < 4; ++k)
            products[k] = _mm_sra_epi32(_mm_mullo_epi32(_mm_set1_epi32(a[row * 4 + k]), rows[k]), count);
        result[row] = _mm_add_epi32(_mm_add_epi32(_mm_add_epi32(products[0], products[1]), products[2]), products[3]);
    }
    for (int row = 0; row < 4; ++row)
        _mm_storeu_si128(reinterpret_cast<__m128i *>(out + row * 4), result[row]);
}

// Sixteen pixels a step from three loads of their 48 bytes: each group of four realigned, then shuffled to RGBA.
void BgrToRgba(const std::uint8_t *bgr, std::uint8_t *rgba, std::size_t count)
{
    const __m128i order = _mm_setr_epi8(2, 1, 0, -128, 5, 4, 3, -128, 8, 7, 6, -128, 11, 10, 9, -128);
    const __m128i alpha = _mm_set1_epi32(static_cast<int>(0xff000000u));
    std::size_t index = 0;
    for (; index + 16 <= count; index += 16)
    {
        const __m128i *source = reinterpret_cast<const __m128i *>(bgr + index * 3);
        const __m128i a = _mm_loadu_si128(source), b = _mm_loadu_si128(source + 1), c = _mm_loadu_si128(source + 2);
        const __m128i groups[4] = {a, _mm_alignr_epi8(b, a, 12), _mm_alignr_epi8(c, b, 8), _mm_srli_si128(c, 4)};
        __m128i *target = reinterpret_cast<__m128i *>(rgba + index * 4);
        for (int group = 0; group < 4; ++group)
            _mm_storeu_si128(target + group, _mm_or_si128(_mm_shuffle_epi8(groups[group], order), alpha));
    }
    ScalarBgrToRgba(bgr + index * 3, rgba + index * 4, count - index);
}

std::uint32_t BgraToRgba(const std::uint8_t *bgra, std::uint8_t *rgba, std::size_t count, bool opaque)
{
    const __m128i order = _mm_setr_epi8(2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15);
    const __m128i alpha = _mm_set1_epi32(opaque ? static_cast<int>(0xff000000u) : 0);
    __m128i all = _mm_set1_epi32(-1), any = _mm_setzero_si128();
    std::size_t index = 0;
    for (; index + 4 <= count; index += 4)
    {
        const __m128i pixels = _mm_loadu_si128(reinterpret_cast<const __m128i *>(bgra + index * 4));
        all = _mm_and_si128(all, pixels);
        any = _mm_or_si128(any, pixels);
        _mm_storeu_si128(reinterpret_cast<__m128i *>(rgba + index * 4), _mm_or_si128(_mm_shuffle_epi8(pixels, order), alpha));
    }
    all = _mm_and_si128(all, _mm_shuffle_epi32(all, _MM_SHUFFLE(1, 0, 3, 2)));
    all = _mm_and_si128(all, _mm_shuffle_epi32(all, _MM_SHUFFLE(2, 3, 0, 1)));
    any = _mm_or_si128(any, _mm_shuffle_epi32(any, _MM_SHUFFLE(1, 0, 3, 2)));
    any = _mm_or_si128(any, _mm_shuffle_epi32(any, _MM_SHUFFLE(2, 3, 0, 1)));
    const std::uint32_t tail = ScalarBgraToRgba(bgra + index * 4, rgba + index * 4, count - index, opaque);
    return ((static_cast<std::uint32_t>(_mm_cvtsi128_si32(all)) >> 24u) & tail & 0xffu) |
        (((static_cast<std::uint32_t>(_mm_cvtsi128_si32(any)) >> 24u) << 8u) | (tail & 0xff00u));
}

void Install(Kernels &kernels)
{
    kernels.bgrToRgba = &BgrToRgba;
    kernels.bgraToRgba = &BgraToRgba;
    kernels.multiplyFixed4 = &MultiplyFixed4;
}
} // namespace

const Backend sse41Backend{SimdBackend::Sse41, [](const CpuFeatureSet &cpu) { return cpu.sse41; }, &Install};
} // namespace Priston::Simd::Detail
