#include "core/GameMath.h"
#include "core/AngleTables.h"
#include "core/CpuFeatures.h"
#include <cstring>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace
{
void Require(bool value, const char* text) { if (!value) throw std::runtime_error(text); }
template<class Matrix, class Identity, class Translate, class Multiply, class Invert>
void CheckMatrices(int scale, Identity identity, Translate translate, Multiply multiply, Invert invert)
{
    Matrix a, b, result, inverse;
    identity(a); identity(b);
    translate(a, 1, -1, 0);
    multiply(result, a, b);
    Require(result._41 == scale && result._42 == -scale && result._43 == 0,
            "identity multiplication changed fixed-point translation units");
    multiply(a, a, b);
    Require(std::memcmp(&a, &result, sizeof(a)) == 0, "in-place multiplication changed the input before completion");
    Require(invert(inverse, a), "translated affine matrix was not invertible");
    multiply(result, a, inverse);
    Require(std::memcmp(&result, &b, sizeof(b)) == 0, "inverse changed fixed-point translation");
    a._44 = 0;
    inverse = b;
    Require(!invert(inverse, a) && std::memcmp(&inverse, &b, sizeof(b)) == 0,
            "non-affine inverse succeeded or modified output");
}
}
int main()
{
    try
    {
        Priston::InitializeCpuFeatures(); initSinCos();
        Require(fONE == 256 && FLOATNS == 8 && wfONE == 32768 && wFLOATS == 15,
                "original position/matrix scales changed");
        smMATRIX shifted{};
        shifted._11 = -257; shifted._12 = -1; shifted._13 = 257;
        smMatrixShift(shifted, 8);
        Require(shifted._11 == -2 && shifted._12 == -1 && shifted._13 == 1,
                "negative fixed-point matrix rounding changed");
        CheckMatrices<smMATRIX>(fONE, smIdentityMatrix, smTranslateMatrix, smMatrixMult, smMatrixInvert);
        // smETranslateMatrix accepts Q8 inputs and converts them to Q15 (shift 7).
        CheckMatrices<smEMATRIX>(wfONE, smEIdentityMatrix,
            [](smEMATRIX& m, int x, int y, int z) { smETranslateMatrix(m, x*fONE, y*fONE, z*fONE); },
            smEMatrixMult, smEMatrixInvert);
        // This helper rotates relative displacements using the original 32-bit
        // products. World positions are translated separately by its callers.
        // FixedMatrixTests covers the retained product-wrap contract.
        GetMoveLocation(200 * fONE, -190 * fONE, 40 * fONE, 0, 0, 0);
        Require(GeoResult_X == 200 * fONE && GeoResult_Y == -190 * fONE && GeoResult_Z == 40 * fONE,
                "movement rotation changed a relative displacement");
        bool rejected = false;
        try { Priston::WorldToFixed(std::numeric_limits<double>::infinity()); } catch (const std::out_of_range&) { rejected = true; }
        Require(rejected, "non-finite coordinate accepted");
        std::cout << "Original Q8/Q15 units, inverse, movement and bounds passed\n";
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
