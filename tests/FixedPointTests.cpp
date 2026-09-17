#include "smLib3d/smd3d.h"
#include "core/CpuFeatures.h"
#include "shared/math/FixedPoint.h"
#include <cstring>
#include <iostream>
#include <limits>
#include <stdexcept>

// Original free-function culling entry point (also declared by its game callers).
int TestScreenView(int x, int y, int z, int bound, POINT3D* localAngle, POINT3D* globalAngle);

namespace
{
void Require(bool value, const char* text) { if (!value) throw std::runtime_error(text); }
void CheckScreenProjection()
{
    const int oldX = MidX, oldY = MidY, oldDistance = viewdistZ;
    MidX = 1920;
    MidY = 1080;
    viewdistZ = 3840;
    smPOINT3D point;
    point.X = 20000 * fONE;
    point.Y = -10000 * fONE;
    point.Z = 100000 * fONE;
    point.xform2d();
    Require(point.x2d == 2688 && point.y2d == 1464, "4K screen projection overflowed Q8 coordinates");
    point.X = -point.X;
    point.Y = -point.Y;
    point.xform2d();
    Require(point.x2d == 1152 && point.y2d == 696, "negative screen projection changed sign or rounding");
    POINT3D angles{};
    // TestScreenView takes whole world units; smPOINT3D::Move converts to Q8.
    Require(TestScreenView(0, 0, 100, 1000000, &angles, &angles),
            "large projected bounds overflowed and culled a visible object");
    point.X = -7; point.Y = 7; point.Z = 9;
    viewdistZ = 10;
    point.xform2d();
    Require(point.x2d == MidX - 7 && point.y2d == MidY - 7, "projection changed original integer division rounding");
    point.Z = 0;
    point.xform2d();
    Require(point.x2d == CLIP_OUT && point.y2d == CLIP_OUT, "zero-depth vertex was projected");
    point.X = std::numeric_limits<int>::max(); point.Z = 1;
    point.xform2d();
    Require(point.x2d == CLIP_OUT && point.y2d == CLIP_OUT, "offscreen projection wrapped into the viewport");
    MidX = oldX; MidY = oldY; viewdistZ = oldDistance;
}
template<class Matrix, class Identity, class Translate, class Multiply, class Invert>
void CheckMatrices(int scale, Identity identity, Translate translate, Multiply multiply, Invert invert)
{
    Matrix a, b, result, inverse;
    identity(a); identity(b);
    translate(a, 40000, -19000, 4000);
    multiply(result, a, b);
    Require(result._41 == 40000 * scale && result._42 == -19000 * scale && result._43 == 4000 * scale,
            "identity multiplication overflowed fixed-point world coordinates");
    multiply(a, a, b);
    Require(std::memcmp(&a, &result, sizeof(a)) == 0, "in-place multiplication changed the input before completion");
    Require(invert(inverse, a), "translated affine matrix was not invertible");
    multiply(result, a, inverse);
    Require(std::memcmp(&result, &b, sizeof(b)) == 0, "inverse changed fixed-point translation");
    a._11 = a._22 = a._33 = 0;
    inverse = b;
    Require(!invert(inverse, a) && std::memcmp(&inverse, &b, sizeof(b)) == 0, "singular inverse succeeded or modified output");
}
}
int main()
{
    try
    {
        using namespace Priston::Math;
        Priston::InitializeCpuFeatures(); initSinCos();
        CheckScreenProjection();
        Require(fONE == PositionScale && FLOATNS == PositionFractionBits && wfONE == MatrixScale && wFLOATS == MatrixFractionBits,
                "original position/matrix scales changed");
        Require(ShiftFloor(-257, 8) == -2 && ShiftFloor(-1, 8) == -1 && ShiftFloor(257, 8) == 1, "negative fixed-point rounding changed");
        CheckMatrices<smMATRIX>(fONE, smIdentityMatrix, smTranslateMatrix, smMatrixMult, smMatrixInvert);
        // smETranslateMatrix accepts Q8 inputs and converts them to Q15 (shift 7).
        CheckMatrices<smEMATRIX>(wfONE, smEIdentityMatrix,
            [](smEMATRIX& m, int x, int y, int z) { smETranslateMatrix(m, x*fONE, y*fONE, z*fONE); },
            smEMatrixMult, smEMatrixInvert);
        GetMoveLocation(20000 * fONE, -19000 * fONE, 4000 * fONE, 0, 0, 0);
        Require(GeoResult_X == 20000 * fONE && GeoResult_Y == -19000 * fONE && GeoResult_Z == 4000 * fONE,
                "movement rotation overflowed at original map distances");
        bool rejected = false;
        try { FromWorld(std::numeric_limits<double>::infinity()); } catch (const std::overflow_error&) { rejected = true; }
        Require(rejected, "non-finite coordinate accepted");
        std::cout << "Original Q8/Q15 units, large translations, inverse, movement and bounds passed\n";
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
