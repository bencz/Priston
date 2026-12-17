#include "core/CpuFeatures.h"
#include "core/simd/SimdKernels.h"

#include <smLib3d/Math.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

namespace
{
using Priston::SimdBackend;
using Priston::Simd::Kernels;

void Require(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}

// Bit for bit, except that a NaN only needs to be a NaN (see Kernels).
template <class Value>
bool Same(const Value *expected, const Value *actual, int count)
{
    for (int index = 0; index < count; ++index)
    {
        const bool expectedNan = expected[index] != expected[index];
        const bool actualNan = actual[index] != actual[index];
        if (expectedNan || actualNan ? expectedNan != actualNan :
                std::memcmp(&expected[index], &actual[index], sizeof(Value)) != 0)
            return false;
    }
    return true;
}

// Values a game matrix meets (signed zeros, tiny and huge magnitudes) and those no kernel may treat differently.
template <class Value>
Value Sample(std::mt19937_64 &random)
{
    static const Value specials[] = {Value(0), -Value(0), Value(1), Value(-1), std::numeric_limits<Value>::denorm_min(),
        -std::numeric_limits<Value>::denorm_min(), std::numeric_limits<Value>::max() / 4, std::numeric_limits<Value>::infinity(),
        std::numeric_limits<Value>::quiet_NaN(), Value(0.1), Value(256)};
    if (random() % 8 == 0)
        return specials[random() % (sizeof(specials) / sizeof(specials[0]))];
    return std::uniform_real_distribution<Value>(Value(-4096), Value(4096))(random);
}

template <class Value, class Kernel>
void CheckProduct(Kernel scalar, Kernel kernel, std::mt19937_64 &random, const char *what)
{
    // Every product -0: a sum from zero is +0, one from the first product -0.
    {
        Value a[16], b[16], expected[16], actual[16];
        for (int index = 0; index < 16; ++index)
        {
            a[index] = -Value(0);
            b[index] = Value(index + 1);
        }
        scalar(a, b, expected);
        kernel(a, b, actual);
        Require(std::memcmp(expected, actual, sizeof(expected)) == 0, what);
    }
    for (int trial = 0; trial < 20000; ++trial)
    {
        Value a[16], b[16], expected[16], actual[16];
        for (int index = 0; index < 16; ++index)
        {
            a[index] = Sample<Value>(random);
            b[index] = Sample<Value>(random);
        }
        scalar(a, b, expected);
        kernel(a, b, actual);
        Require(Same(expected, actual, 16), what);
        // The output may be either input.
        Value aliased[16];
        std::memcpy(aliased, a, sizeof(a));
        kernel(aliased, b, aliased);
        Require(Same(expected, aliased, 16), what);
    }
}

void CheckPalette(const Kernels &scalar, const Kernels &kernels, std::mt19937_64 &random)
{
    for (int trial = 0; trial < 20000; ++trial)
    {
        double matrix[16];
        for (double &value : matrix)
            value = random() % 50 == 0 ? Sample<double>(random) : std::uniform_real_distribution<double>(-1e4, 1e4)(random);
        if (trial % 97 == 0)
            matrix[random() % 16] = 3.4028235e38 * (random() & 1 ? 1.0000001 : 0.9999999);
        float expected[12] = {}, actual[12] = {};
        const bool expectedPacked = scalar.packAffineRows(matrix, expected);
        const bool actualPacked = kernels.packAffineRows(matrix, actual);
        Require(expectedPacked == actualPacked, "a palette pack disagrees with scalar on its range check");
        if (expectedPacked)
            Require(Same(expected, actual, 12), "a palette pack differs from scalar");

        float bone[12], boxMinimum[3], boxMaximum[3];
        for (float &value : bone)
            value = random() % 200 == 0 ? Sample<float>(random) : std::uniform_real_distribution<float>(-64.0f, 64.0f)(random);
        for (int axis = 0; axis < 3; ++axis)
        {
            boxMinimum[axis] = std::uniform_real_distribution<float>(-512.0f, 0.0f)(random);
            boxMaximum[axis] = trial % 50 == 0 ? boxMinimum[axis] - 1.0f :
                std::uniform_real_distribution<float>(0.0f, 512.0f)(random);
        }
        float lowExpected[3], highExpected[3], lowActual[3], highActual[3];
        const bool expectedBounds = scalar.boneBoxBounds(bone, boxMinimum, boxMaximum, lowExpected, highExpected);
        const bool actualBounds = kernels.boneBoxBounds(bone, boxMinimum, boxMaximum, lowActual, highActual);
        Require(expectedBounds == actualBounds, "bone box bounds disagree with scalar on their validity");
        if (expectedBounds)
            Require(Same(lowExpected, lowActual, 3) && Same(highExpected, highActual, 3),
                "bone box bounds differ from scalar");
    }
}

void CheckTextRows(const Kernels &scalar, const Kernels &kernels, std::mt19937_64 &random)
{
    for (std::size_t count = 0; count <= 70; ++count)
        for (int trial = 0; trial < 200; ++trial)
        {
            std::vector<std::uint32_t> bgra(count + 1, 0xff000000u);
            const int inkChance = trial % 4 == 0 ? 0 : 1 + trial % 7;
            for (std::size_t index = 0; index < count; ++index)
                if (inkChance && static_cast<int>(random() % 8) < inkChance)
                    bgra[index] = static_cast<std::uint32_t>(random()) | (random() % 3 == 0 ? 0xff000000u : 0u);
            std::vector<std::uint32_t> expected(count + 1, 0x12345678u), actual(count + 1, 0x12345678u);
            std::size_t expectedFirst = 99, expectedLast = 99, actualFirst = 77, actualLast = 77;
            scalar.convertTextRow(bgra.data(), expected.data(), count, &expectedFirst, &expectedLast);
            kernels.convertTextRow(bgra.data(), actual.data(), count, &actualFirst, &actualLast);
            Require(expected == actual && expectedFirst == actualFirst && expectedLast == actualLast,
                "a text row differs from scalar or wrote past its pixels");
        }
}

// Pixel rows of every length up to 70 at every byte offset of 0 to 3, each output written exactly over its pixels.
void CheckPixelRows(const Kernels &scalar, const Kernels &kernels, std::mt19937_64 &random)
{
    for (std::size_t count = 0; count <= 70; ++count)
        for (std::size_t offset = 0; offset < 4; ++offset)
            for (int trial = 0; trial < 12; ++trial)
            {
                std::vector<std::uint8_t> source(offset + count * 8 + 8), lower(offset + count * 8 + 8);
                for (auto &byte : source)
                    byte = static_cast<std::uint8_t>(random());
                for (auto &byte : lower)
                    byte = static_cast<std::uint8_t>(random());
                if (trial % 3 == 0)
                    for (std::size_t index = 0; index < count; ++index)
                        source[offset + index * 4 + 3] = trial % 2 ? 255 : static_cast<std::uint8_t>(random() % 2 ? 255 : 0);
                std::vector<std::uint8_t> expected(offset + count * 4 + 4, 0x5a), actual(expected);
                scalar.bgrToRgba(source.data() + offset, expected.data() + offset, count);
                kernels.bgrToRgba(source.data() + offset, actual.data() + offset, count);
                Require(expected == actual, "a BGR row differs from scalar or wrote past its pixels");
                for (const bool opaque : {false, true})
                {
                    std::fill(expected.begin(), expected.end(), 0x5a);
                    std::fill(actual.begin(), actual.end(), 0x5a);
                    const auto expectedAlphas = scalar.bgraToRgba(source.data() + offset, expected.data() + offset, count, opaque);
                    const auto actualAlphas = kernels.bgraToRgba(source.data() + offset, actual.data() + offset, count, opaque);
                    Require(expected == actual && expectedAlphas == actualAlphas,
                        "a BGRA row differs from scalar or wrote past its pixels");
                }
                std::fill(expected.begin(), expected.end(), 0x5a);
                std::fill(actual.begin(), actual.end(), 0x5a);
                scalar.averageRgbaQuads(source.data() + offset, lower.data() + offset, expected.data() + offset, count);
                kernels.averageRgbaQuads(source.data() + offset, lower.data() + offset, actual.data() + offset, count);
                Require(expected == actual, "a mip row differs from scalar or wrote past its pixels");
            }
}

void CheckPaletteBatches(const Kernels &scalar, const Kernels &kernels, std::mt19937_64 &random)
{
    for (std::size_t count = 0; count <= 21; ++count)
        for (int trial = 0; trial < 300; ++trial)
        {
            std::vector<double> storage(count * 16 + 1);
            for (double &value : storage)
                value = std::uniform_real_distribution<double>(-1e4, 1e4)(random);
            if (count && trial % 5 == 0)
                storage[random() % (count * 16)] = random() & 1 ? std::numeric_limits<double>::quiet_NaN() : 1e39;
            std::vector<const double *> matrices(count);
            for (std::size_t index = 0; index < count; ++index)
                matrices[index] = storage.data() + index * 16;
            std::vector<float> expected(count * 12 + 1, 7.0f), actual(count * 12 + 1, 7.0f);
            const bool expectedPacked = scalar.packAffineRowsMany(matrices.data(), count, expected.data());
            const bool actualPacked = kernels.packAffineRowsMany(matrices.data(), count, actual.data());
            Require(expectedPacked == actualPacked, "a palette batch disagrees with scalar on its range check");
            if (expectedPacked)
                Require(std::memcmp(expected.data(), actual.data(), expected.size() * sizeof(float)) == 0,
                    "a palette batch differs from scalar or wrote past its entries");

            const std::size_t boneCount = 1 + random() % 6;
            std::vector<float> palette(boneCount * 12);
            for (float &value : palette)
                value = random() % 300 == 0 ? Sample<float>(random) : std::uniform_real_distribution<float>(-64.0f, 64.0f)(random);
            std::vector<std::uint32_t> bones(count);
            std::vector<float> boxes(count * 6 + 1);
            for (std::size_t box = 0; box < count; ++box)
            {
                bones[box] = static_cast<std::uint32_t>(random() % boneCount);
                for (int axis = 0; axis < 3; ++axis)
                {
                    boxes[axis * count + box] = std::uniform_real_distribution<float>(-512.0f, 0.0f)(random);
                    boxes[(axis + 3) * count + box] = trial % 40 == 0 ? boxes[axis * count + box] - 1.0f :
                        std::uniform_real_distribution<float>(0.0f, 512.0f)(random);
                }
            }
            const float *boxMinimum[3] = {boxes.data(), boxes.data() + count, boxes.data() + 2 * count};
            const float *boxMaximum[3] = {boxes.data() + 3 * count, boxes.data() + 4 * count, boxes.data() + 5 * count};
            std::vector<float> results[2][6];
            std::vector<std::uint8_t> valid[2];
            for (int run = 0; run < 2; ++run)
            {
                float *low[3], *high[3];
                for (int axis = 0; axis < 3; ++axis)
                {
                    results[run][axis].assign(count + 1, 0.0f);
                    results[run][axis + 3].assign(count + 1, 0.0f);
                    low[axis] = results[run][axis].data();
                    high[axis] = results[run][axis + 3].data();
                }
                valid[run].assign(count + 1, 9);
                (run ? kernels : scalar).boneBoxesBounds(palette.data(), bones.data(), boxMinimum, boxMaximum, count,
                    low, high, valid[run].data());
            }
            Require(valid[0] == valid[1], "bone box batch validity differs from scalar or wrote past its boxes");
            for (std::size_t box = 0; box < count; ++box)
                if (valid[0][box])
                    for (int axis = 0; axis < 6; ++axis)
                        Require(Same(&results[0][axis][box], &results[1][axis][box], 1), "a bone box batch differs from scalar");
        }
}

Priston::Simd::PlaneSet6 RandomPlanes(std::mt19937_64 &random)
{
    Priston::Simd::PlaneSet6 planes{};
    for (int plane = 0; plane < 6; ++plane)
    {
        planes.offset[plane] = std::uniform_real_distribution<float>(-50.0f, 50.0f)(random);
        for (int component = 0; component < 3; ++component)
        {
            const float coefficient = random() % 20 == 0 ? Sample<float>(random) :
                std::uniform_real_distribution<float>(-1.0f, 1.0f)(random);
            planes.coefficient[component][plane] = coefficient;
            planes.selectMaximum[component][plane] = coefficient >= 0 ? ~0u : 0u;
        }
    }
    return planes;
}

void CheckClip(const Kernels &scalar, const Kernels &kernels, std::mt19937_64 &random)
{
    int inside = 0;
    for (int trial = 0; trial < 50000; ++trial)
    {
        const auto planes = RandomPlanes(random);
        float minimum[3], maximum[3];
        for (int axis = 0; axis < 3; ++axis)
        {
            minimum[axis] = random() % 50 == 0 ? Sample<float>(random) : std::uniform_real_distribution<float>(-80.0f, 40.0f)(random);
            maximum[axis] = minimum[axis] + std::uniform_real_distribution<float>(0.0f, 60.0f)(random);
        }
        const bool expected = scalar.boxIntersectsPlanes6(planes, minimum, maximum);
        inside += expected;
        Require(expected == kernels.boxIntersectsPlanes6(planes, minimum, maximum),
            "a clip test disagrees with scalar");
    }
    Require(inside > 1000 && inside < 49000, "the clip fixture tests neither side");
    for (std::size_t count = 0; count <= 40; ++count)
        for (int trial = 0; trial < 200; ++trial)
        {
            const auto planes = RandomPlanes(random);
            std::vector<float> storage(count * 6 + 1);
            const float *bounds[6];
            for (int axis = 0; axis < 6; ++axis)
                bounds[axis] = storage.data() + axis * count;
            for (std::size_t box = 0; box < count; ++box)
                for (int axis = 0; axis < 3; ++axis)
                {
                    float &minimum = storage[axis * count + box];
                    minimum = random() % 50 == 0 ? Sample<float>(random) :
                        std::uniform_real_distribution<float>(-80.0f, 40.0f)(random);
                    storage[(axis + 3) * count + box] = minimum + std::uniform_real_distribution<float>(0.0f, 60.0f)(random);
                }
            std::vector<std::uint8_t> expected(count + 1, 7), actual(count + 1, 7);
            scalar.boxesIntersectPlanes6(planes, bounds, count, expected.data());
            kernels.boxesIntersectPlanes6(planes, bounds, count, actual.data());
            Require(expected == actual, "a batch clip test differs from scalar or wrote past its boxes");
        }
}

void CheckBackend(const Kernels &scalar, const Kernels &kernels, std::mt19937_64 &random)
{
    CheckClip(scalar, kernels, random);
    CheckPaletteBatches(scalar, kernels, random);
    CheckTextRows(scalar, kernels, random);
    CheckPixelRows(scalar, kernels, random);
    CheckPalette(scalar, kernels, random);
    CheckProduct<double>(scalar.multiplyColumnMajor4d, kernels.multiplyColumnMajor4d, random,
        "a column-major double product differs from scalar");
    CheckProduct<double>(scalar.multiplyRowMajor4d, kernels.multiplyRowMajor4d, random,
        "a row-major double product differs from scalar");
    CheckProduct<float>(scalar.multiplyRowMajor4f, kernels.multiplyRowMajor4f, random,
        "a row-major float product differs from scalar");
    CheckProduct<float>(scalar.multiplyRowMajor4fFromZero, kernels.multiplyRowMajor4fFromZero, random,
        "a row-major float product from zero differs from scalar");
    for (int trial = 0; trial < 20000; ++trial)
    {
        int a[16], b[16], expected[16], actual[16];
        for (int index = 0; index < 16; ++index)
        {
            a[index] = static_cast<int>(random());
            b[index] = trial & 1 ? static_cast<int>(random()) : static_cast<int>(random() % 65536) - 32768;
        }
        const int shift = static_cast<int>(random() % 32);
        scalar.multiplyFixed4(a, b, expected, shift);
        kernels.multiplyFixed4(a, b, actual, shift);
        Require(std::memcmp(expected, actual, sizeof(expected)) == 0, "a fixed-point product differs from scalar");
        kernels.multiplyFixed4(a, b, a, shift);
        Require(std::memcmp(expected, a, sizeof(expected)) == 0, "an aliased fixed-point product differs from scalar");

        float in[16], converted[16], reference[16];
        int fixedExpected[16], fixedActual[16];
        for (int index = 0; index < 16; ++index)
            in[index] = random() % 9 == 0 ? -0.0f : std::uniform_real_distribution<float>(-1e6f, 1e6f)(random);
        scalar.floatToFixed16(in, fixedExpected, 256.0f);
        kernels.floatToFixed16(in, fixedActual, 256.0f);
        Require(std::memcmp(fixedExpected, fixedActual, sizeof(fixedExpected)) == 0,
            "a float to fixed conversion differs from scalar");
        const float divisor = trial % 3 == 0 ? 256.0f : trial % 3 == 1 ? 32768.0f : 100.0f;
        scalar.fixedToFloat16(b, reference, divisor);
        kernels.fixedToFloat16(b, converted, divisor);
        Require(Same(reference, converted, 16), "a fixed to float conversion differs from scalar");
    }
}

void TestKernels()
{
    const Priston::CpuFeatureSet &cpu = Priston::GetCpuFeatures();
    Kernels scalar;
    Require(Priston::Simd::KernelsFor(SimdBackend::Scalar, scalar), "no scalar kernels");
    std::mt19937_64 random(42);
    for (const SimdBackend backend :
         {SimdBackend::Sse2, SimdBackend::Sse41, SimdBackend::Avx2, SimdBackend::Avx512, SimdBackend::Neon})
    {
        Kernels kernels;
        if (!Priston::Simd::KernelsFor(backend, kernels))
            continue;
        CheckBackend(scalar, kernels, random);
        std::printf("kernels up to %s: equal to scalar\n", Priston::SimdBackendName(backend));
    }
    // The CPU's widest backend runs, whatever this program was built on.
    const SimdBackend active = Priston::Simd::Active().backend;
    Kernels widest;
    if (cpu.avx512 && Priston::Simd::KernelsFor(SimdBackend::Avx512, widest))
        Require(active == SimdBackend::Avx512, "an AVX-512 CPU did not get the AVX-512 kernels");
    else if (cpu.avx2 && Priston::Simd::KernelsFor(SimdBackend::Avx2, widest))
        Require(active == SimdBackend::Avx2, "an AVX2 CPU did not get the AVX2 kernels");
    std::printf("active kernels: %s (%s)\n", Priston::SimdBackendName(active), Priston::GetCpuFeatureSummary());

    // The library's product is the dispatched one.
    smLib3d::Matrix a, b;
    for (int index = 0; index < 16; ++index)
    {
        a.values[index] = Sample<double>(random);
        b.values[index] = Sample<double>(random);
    }
    double expected[16];
    scalar.multiplyColumnMajor4d(a.values.data(), b.values.data(), expected);
    Require(Same(expected, smLib3d::Multiply(a, b).values.data(), 16), "smLib3d::Multiply differs from scalar");
}

void Benchmark()
{
    std::vector<double> matrices(16 * 1024);
    std::mt19937_64 random(1);
    for (double &value : matrices)
        value = std::uniform_real_distribution<double>(-2.0, 2.0)(random);
    for (const SimdBackend backend :
         {SimdBackend::Scalar, SimdBackend::Sse2, SimdBackend::Sse41, SimdBackend::Avx2, SimdBackend::Avx512})
    {
        Kernels kernels;
        if (!Priston::Simd::KernelsFor(backend, kernels))
            continue;
        double out[16] = {};
        const auto start = std::chrono::steady_clock::now();
        for (int round = 0; round < 1000; ++round)
            for (int index = 0; index + 1 < 1024; ++index)
                kernels.multiplyColumnMajor4d(&matrices[index * 16], &matrices[(index + 1) * 16], out);
        const double ns =
            std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count() / (1000.0 * 1023.0);
        std::printf("%s: %.2f ns per double product (%g)\n", Priston::SimdBackendName(backend), ns, out[5]);
    }
    for (const SimdBackend backend : {SimdBackend::Scalar, SimdBackend::Sse2, SimdBackend::Sse41, SimdBackend::Avx2, SimdBackend::Avx512})
    {
        Kernels kernels;
        if (!Priston::Simd::KernelsFor(backend, kernels))
            continue;
        float rows[12] = {}, low[3] = {}, high[3] = {};
        const float boxMinimum[3] = {-20.0f, -3.0f, -9.0f}, boxMaximum[3] = {14.0f, 30.0f, 2.0f};
        auto start = std::chrono::steady_clock::now();
        for (int round = 0; round < 1000; ++round)
            for (int index = 0; index < 1024; ++index)
                kernels.packAffineRows(&matrices[index * 16], rows);
        const double pack = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count() / 1024000.0;
        start = std::chrono::steady_clock::now();
        for (int round = 0; round < 1000; ++round)
            for (int index = 0; index < 1024; ++index)
                kernels.boneBoxBounds(rows, boxMinimum, boxMaximum, low, high);
        const double bounds = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count() / 1024000.0;
        std::printf("%s: %.2f ns per palette entry, %.2f ns per bone box (%g %g)\n", Priston::SimdBackendName(backend), pack,
            bounds, rows[3], low[1]);
        std::mt19937_64 planeRandom(5);
        const auto planes = RandomPlanes(planeRandom);
        int hits = 0;
        start = std::chrono::steady_clock::now();
        for (int round = 0; round < 1000; ++round)
            for (int index = 0; index < 1024; ++index)
            {
                const float *box = reinterpret_cast<const float *>(&matrices[index * 16]);
                hits += kernels.boxIntersectsPlanes6(planes, box, box + 3);
            }
        const double clip = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count() / 1024000.0;
        std::printf("%s: %.2f ns per clip test (%d)\n", Priston::SimdBackendName(backend), clip, hits);
        std::vector<float> boxes(6 * 4096);
        for (std::size_t index = 0; index < boxes.size(); ++index)
            boxes[index] = std::uniform_real_distribution<float>(-60.0f, 60.0f)(planeRandom) + (index >= 3 * 4096 ? 60.0f : 0.0f);
        const float *boxAxes[6];
        for (int axis = 0; axis < 6; ++axis)
            boxAxes[axis] = boxes.data() + axis * 4096;
        std::vector<std::uint8_t> visible(4096);
        start = std::chrono::steady_clock::now();
        for (int round = 0; round < 1000; ++round)
            kernels.boxesIntersectPlanes6(planes, boxAxes, 4096, visible.data());
        const double batch = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count() / 4096000.0;
        std::printf("%s: %.2f ns per box in a batch (%d)\n", Priston::SimdBackendName(backend), batch, visible[17]);
        std::vector<const double *> palettes(1024);
        for (int index = 0; index < 1024; ++index)
            palettes[index] = &matrices[index * 16];
        std::vector<float> packed(1024 * 12);
        start = std::chrono::steady_clock::now();
        for (int round = 0; round < 1000; ++round)
            kernels.packAffineRowsMany(palettes.data(), 1024, packed.data());
        const double packMany = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count() / 1024000.0;
        std::vector<std::uint32_t> boxBones(1024);
        for (int index = 0; index < 1024; ++index)
            boxBones[index] = static_cast<std::uint32_t>(index % 64);
        const float *batchMinimum[3] = {boxes.data(), boxes.data() + 4096, boxes.data() + 8192};
        const float *batchMaximum[3] = {boxes.data() + 12288, boxes.data() + 16384, boxes.data() + 20480};
        std::vector<float> lowHigh(6 * 1024);
        float *lowAxes[3] = {lowHigh.data(), lowHigh.data() + 1024, lowHigh.data() + 2048};
        float *highAxes[3] = {lowHigh.data() + 3072, lowHigh.data() + 4096, lowHigh.data() + 5120};
        std::vector<std::uint8_t> fine(1024);
        start = std::chrono::steady_clock::now();
        for (int round = 0; round < 1000; ++round)
            kernels.boneBoxesBounds(packed.data(), boxBones.data(), batchMinimum, batchMaximum, 1024, lowAxes, highAxes, fine.data());
        const double boxesMany = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count() / 1024000.0;
        std::vector<std::uint32_t> textIn(1920), textOut(1920);
        for (std::size_t index = 0; index < textIn.size(); ++index)
            textIn[index] = index % 5 == 0 ? static_cast<std::uint32_t>(planeRandom()) : 0xff000000u;
        std::size_t textFirst = 0, textLast = 0;
        start = std::chrono::steady_clock::now();
        for (int round = 0; round < 2000; ++round)
            kernels.convertTextRow(textIn.data(), textOut.data(), textIn.size(), &textFirst, &textLast);
        const double text = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count() /
            (2000.0 * 1920.0);
        std::printf("%s: %.3f ns per text pixel (%zu)\n", Priston::SimdBackendName(backend), text, textLast);
        std::vector<std::uint8_t> imageIn(1024 * 2 * 4), imageOut(1024 * 4);
        for (auto &byte : imageIn)
            byte = static_cast<std::uint8_t>(planeRandom());
        const auto perPixel = [&start](double pixels) {
            return std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count() / pixels;
        };
        start = std::chrono::steady_clock::now();
        for (int round = 0; round < 20000; ++round)
            kernels.bgrToRgba(imageIn.data(), imageOut.data(), 1024);
        const double bgr = perPixel(20000.0 * 1024.0);
        std::uint32_t alphas = 0;
        start = std::chrono::steady_clock::now();
        for (int round = 0; round < 20000; ++round)
            alphas += kernels.bgraToRgba(imageIn.data(), imageOut.data(), 1024, false);
        const double bgra = perPixel(20000.0 * 1024.0);
        start = std::chrono::steady_clock::now();
        for (int round = 0; round < 20000; ++round)
            kernels.averageRgbaQuads(imageIn.data(), imageIn.data() + 4096, imageOut.data(), 512);
        const double quads = perPixel(20000.0 * 512.0);
        std::printf("%s: %.3f ns per BGR pixel, %.3f per BGRA pixel, %.3f per mip texel (%u %u)\n",
            Priston::SimdBackendName(backend), bgr, bgra, quads, alphas, imageOut[5]);
        std::printf("%s: %.2f ns per palette entry in a batch, %.2f ns per bone box in a batch (%d)\n",
            Priston::SimdBackendName(backend), packMany, boxesMany, fine[3]);
    }
}
} // namespace

int main(int argc, char **argv)
{
    try
    {
        TestKernels();
        if (argc == 2 && std::strcmp(argv[1], "--benchmark") == 0)
            Benchmark();
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
