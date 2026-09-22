#include "presentation/effects/math/MATRIX4.H"

#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <stdexcept>

void EffectMatrixReference(const matrix4& a, const matrix4& b, matrix4* result);

#ifdef PRISTON_TEST_CPU_FALLBACK
extern int effectMatrixCpuQueries;
#endif

namespace
{
static_assert(sizeof(matrix4) == 16 * sizeof(float), "Matrix layout changed");
static_assert(alignof(matrix4) == alignof(float), "Matrix alignment changed");

struct alignas(16) MatrixSlot
{
    float before = 12345.f;
    matrix4 value;
    float after = -54321.f;
};
static_assert(offsetof(MatrixSlot, value) == sizeof(float), "Test needs an unaligned matrix");

void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

void Equal(const matrix4& actual, const matrix4& expected, const char* message)
{
    for (int row = 0; row < 4; ++row)
        for (int col = 0; col < 4; ++col)
        {
            const float a = actual.m[row][col], e = expected.m[row][col];
            // NaN payloads are not part of the numeric contract. Finite values,
            // infinities and signed zero must match bit for bit, not by epsilon.
            if (std::isnan(a) && std::isnan(e)) continue;
            Require(std::memcmp(&a, &e, sizeof(float)) == 0, message);
        }
}

void Check(const matrix4& a, const matrix4& b)
{
    matrix4 expected;
    EffectMatrixReference(a, b, &expected);
    MatrixSlot left, right, out;
    left.value = a;
    right.value = b;
    out.value = left.value * right.value;
    Equal(out.value, expected, "operator* changed the product");
    MatMult(left.value, right.value, &out.value);
    Equal(out.value, expected, "MatMult changed the product");
    Require(std::memcmp(&left.value, &a, sizeof(a)) == 0 &&
        std::memcmp(&right.value, &b, sizeof(b)) == 0, "An input was modified");
    Require(out.before == 12345.f && out.after == -54321.f &&
        left.before == 12345.f && left.after == -54321.f &&
        right.before == 12345.f && right.after == -54321.f, "A matrix access exceeded its storage");

    // Preserve the existing alias behavior; it is NOT the general A*B product.
    matrix4 aliasExpected = a;
    EffectMatrixReference(aliasExpected, b, &aliasExpected);
    MatMult(left.value, right.value, &left.value);
    Equal(left.value, aliasExpected, "MatMult left-alias behavior changed");
    left.value = a;
    aliasExpected = b;
    EffectMatrixReference(a, aliasExpected, &aliasExpected);
    MatMult(left.value, right.value, &right.value);
    Equal(right.value, aliasExpected, "MatMult right-alias behavior changed");
    aliasExpected = a;
    EffectMatrixReference(aliasExpected, aliasExpected, &aliasExpected);
    MatMult(left.value, left.value, &left.value);
    Equal(left.value, aliasExpected, "MatMult self-alias behavior changed");
}

matrix4 RandomMatrix(std::mt19937& random, bool wide)
{
    matrix4 result;
    for (auto& row : result.m)
        for (float& value : row)
        {
            value = (static_cast<int>(random() % 16385) - 8192) / 8192.f;
            if (wide) value = std::ldexp(value, static_cast<int>(random() % 101) - 50);
        }
    return result;
}

void CheckCases()
{
    const matrix4 identity = matrix4::Identity;
    const matrix4 scale = matrix4::Scale(point3(2.f, 3.f, 4.f));
    const matrix4 translation = matrix4::Translation(point3(5.f, 7.f, 11.f));
    Check(identity, identity);
    Check(scale, translation);
    Check(translation, scale);
    const matrix4 composed = translation * scale;
    Require(composed._41 == 10.f && composed._42 == 21.f && composed._43 == 44.f,
        "Row-vector translation or multiplication order changed");

    // (p0+p1)+(p2+p3) gives zero here, while ((p0+p1)+p2)+p3 gives one.
    matrix4 cancellation = identity, ones = identity;
    cancellation._11 = 1.e20f;
    cancellation._12 = 1.f;
    cancellation._13 = -1.e20f;
    cancellation._14 = 1.f;
    ones._11 = ones._21 = ones._31 = ones._41 = 1.f;
    Check(cancellation, ones);
    Require((cancellation * ones)._11 == 1.f, "The sum was reassociated");

    for (float value : {0.f, -0.f, std::numeric_limits<float>::denorm_min(),
        std::numeric_limits<float>::min(), std::numeric_limits<float>::max(),
        std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
    {
        matrix4 special;
        for (auto& row : special.m)
            for (float& element : row) element = value;
        Check(special, ones);
        Check(identity, special);
    }

    std::mt19937 random(0x4EFFEC7u);
    for (int test = 0; test < 20000; ++test)
        Check(RandomMatrix(random, test % 2 == 0), RandomMatrix(random, test % 2 == 0));

    // Same composition as the sphere/doughnut emitters: translation * rotation.
    for (int test = 0; test < 500; ++test)
    {
        matrix4 rotation = identity;
        rotation.Rotate(test * .017f, test * -.031f, test * .023f);
        Check(matrix4::Translation(point3(test * .3f, -test * .7f, 50.f)), rotation);
    }
}

void Benchmark()
{
    std::mt19937 random(0x4EFFEC7u);
    std::array<matrix4, 64> inputs;
    for (auto& input : inputs) input = RandomMatrix(random, false);
    volatile float checksum = 0.f;
    constexpr int iterations = 1000000;
    for (int sample = 0; sample < 7; ++sample)
        for (int operation = 0; operation < 2; ++operation)
        {
            const auto start = std::chrono::steady_clock::now();
            for (int i = 0; i < iterations; ++i)
            {
                matrix4 out;
                const auto& a = inputs[i & 63];
                const auto& b = inputs[(i + 1) & 63];
                if (operation == 0) out = a * b;
                else MatMult(a, b, &out);
                checksum += out.m[i & 3][(i >> 2) & 3];
            }
            const double ns = std::chrono::duration<double, std::nano>(
                std::chrono::steady_clock::now() - start).count() / iterations;
            std::printf("sample=%d %s ns/matrix=%.3f\n", sample,
                operation == 0 ? "operator*" : "MatMult", ns);
        }
    std::printf("checksum=%.9g\n", static_cast<double>(checksum));
}
}

int main(int argc, char** argv)
{
    try
    {
        CheckCases();
#ifdef PRISTON_TEST_CPU_FALLBACK
#if defined(PRISTON_ENABLE_X86_SIMD) && PRISTON_ENABLE_X86_SIMD && \
    (defined(_M_X64) || defined(__x86_64__))
        Require(effectMatrixCpuQueries == 1, "SIMD selection must consult CpuFeatures exactly once");
#else
        Require(effectMatrixCpuQueries == 0, "A scalar-only build must not query x86 capabilities");
#endif
#endif
        std::puts("Effect matrices: exact products, alias behavior, unaligned storage and emitter compositions passed.");
        if (argc == 2 && std::strcmp(argv[1], "--benchmark") == 0) Benchmark();
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
