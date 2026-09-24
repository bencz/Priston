#include "core/GameMath.h"
#include "core/AngleTables.h"
#include "core/CpuFeatures.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <stdexcept>

namespace
{
template<class Matrix>
Matrix Reference(const Matrix& a, const Matrix& b, int shift, bool reverse)
{
    std::array<std::uint32_t, 16> left{}, right{}, result{};
    std::memcpy(left.data(), reverse ? &b : &a, sizeof(a));
    std::memcpy(right.data(), reverse ? &a : &b, sizeof(b));
    for(int row = 0; row < 4; ++row)
        for(int col = 0; col < 4; ++col)
            for(int k = 0; k < 4; ++k)
            {
                // Legacy arithmetic wraps each product to 32 bits, then shifts
                // each term before summing. A 64-bit dot product is different.
                const std::uint32_t product = left[row * 4 + k] * right[k * 4 + col];
                const std::uint32_t term = (product >> shift) |
                    ((product & 0x80000000u) ? (~0u << (32 - shift)) : 0u);
                result[row * 4 + col] += term;
            }
    Matrix out;
    std::memcpy(&out, result.data(), sizeof(out));
    return out;
}

template<class Matrix, class Multiply>
void Check(const Matrix& a, const Matrix& b, int shift, bool reverse, Multiply multiply)
{
    const auto expected = Reference(a, b, shift, reverse);
    Matrix left = a, right = b, out{};
    multiply(out, left, right);
    if(std::memcmp(&out, &expected, sizeof(out))) throw std::runtime_error("matrix result mismatch");
    multiply(left, left, right);
    if(std::memcmp(&left, &expected, sizeof(left))) throw std::runtime_error("left alias mismatch");
    left = a;
    multiply(right, left, right);
    if(std::memcmp(&right, &expected, sizeof(right))) throw std::runtime_error("right alias mismatch");
    left = a;
    const auto squared = Reference(a, a, shift, reverse);
    multiply(left, left, left);
    if(std::memcmp(&left, &squared, sizeof(left))) throw std::runtime_error("self alias mismatch");
}
}

int main(int argc, char** argv)
{
    try
    {
        Priston::InitializeCpuFeatures();
        std::mt19937 random(0xC017u);
        for(int test = 0; test < 10000; ++test)
        {
            std::array<std::uint32_t, 16> a{}, b{};
            for(int i = 0; i < 16; ++i)
            {
                a[i] = random(); b[i] = random();
                if(test < 1000) { a[i] &= 1023u; b[i] &= 1023u; }
                if(test == 0) a[i] = b[i] = 0;
                if(test == 1) a[i] = b[i] = (i % 5 == 0 ? fONE : 0);
            }
            smMATRIX ma, mb;
            smEMATRIX ea, eb;
            std::memcpy(&ma, a.data(), sizeof(ma)); std::memcpy(&mb, b.data(), sizeof(mb));
            std::memcpy(&ea, a.data(), sizeof(ea)); std::memcpy(&eb, b.data(), sizeof(eb));
            Check(ma, mb, FLOATNS, false, smMatrixMult);
            Check(ma, mb, FLOATNS, true, smMatrixMult2);
            Check(ea, eb, wFLOATS, false, smEMatrixMult);
            Check(ea, eb, wFLOATS, true, smEMatrixMult2);
        }
        if(argc > 1 && std::strcmp(argv[1], "--benchmark") == 0)
        {
            std::array<smMATRIX, 64> matrices{};
            for(auto& matrix : matrices)
            {
                std::array<int, 16> values{};
                for(auto& value : values) value = int(random() % 1024) - 512;
                std::memcpy(&matrix, values.data(), sizeof(matrix));
            }
            volatile std::uint32_t checksum = 0;
            for(int sample = 0; sample < 7; ++sample)
            {
                const auto start = std::chrono::steady_clock::now();
                for(int i = 0; i < 1000000; ++i)
                {
                    smMATRIX out;
                    smMatrixMult(out, matrices[i & 63], matrices[(i + 1) & 63]);
                    checksum ^= static_cast<std::uint32_t>(out._11);
                }
                const double ns = std::chrono::duration<double, std::nano>(
                    std::chrono::steady_clock::now() - start).count() / 1000000;
                std::printf("sample=%d ns_per_matrix=%.3f\n", sample, ns);
            }
            std::printf("checksum=%u backend=%s\n", checksum,
                Priston::SimdBackendName(Priston::GetCpuFeatures().preferredSimdBackend));
        }
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
