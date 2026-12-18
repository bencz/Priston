#include "core/GameMath.h"
#include "core/AngleTables.h"

#include <cmath>
#include <cfloat>
#include <cstring>
#include <limits>
#include <stdexcept>

#include "core/simd/SimdKernels.h"

namespace
{
// The kernels for this CPU (Simd::Active), looked up once.
const Priston::Simd::Kernels &Kernels()
{
    static const Priston::Simd::Kernels &kernels = Priston::Simd::Active();
    return kernels;
}
}


// smMATRIX and smEMATRIX have identical layouts (16 ints) and differ only in their
// fixed-point scale (fONE vs wfONE) and the trig table used. These templated helpers
// hold the one true implementation; the public smXxx / smEXxx wrappers below stay as
// distinct symbols (ABI preserved) and just call in with the right constants, so the
// generated code - and every result - is bit-identical to the former duplicates.
namespace
{
    template <class M> void ZeroMatrixImpl(M& m)
    {
        ZeroMemory(&m, sizeof(M));
    }

    template <class M> void IdentityMatrixImpl(M& m, int one)
    {
        m._11 = one;  m._12 = 0;    m._13 = 0;    m._14 = 0;
        m._21 = 0;    m._22 = one;  m._23 = 0;    m._24 = 0;
        m._31 = 0;    m._32 = 0;    m._33 = one;  m._34 = 0;
        m._41 = 0;    m._42 = 0;    m._43 = 0;    m._44 = one;
    }

    // Rotation helpers write the same four cells as the originals; the caller passes
    // the cosine/sine already scaled by the appropriate table.
    template <class M> void RotateXImpl(M& m, int cosine, int sine)
    {
        m._22 = cosine;  m._23 = sine;
        m._32 = -sine;   m._33 = cosine;
    }

    template <class M> void RotateYImpl(M& m, int cosine, int sine)
    {
        m._11 = cosine;  m._13 = -sine;
        m._31 = sine;    m._33 = cosine;
    }

    template <class M> void RotateZImpl(M& m, int cosine, int sine)
    {
        m._11 = cosine;  m._12 = sine;
        m._21 = -sine;   m._22 = cosine;
    }

    template <class M> void TranslateMatrixImpl(M& m, int x, int y, int z, int shift)
    {
        m._41 = x << shift;
        m._42 = y << shift;
        m._43 = z << shift;
    }

    template <class M> void MatrixShiftImpl(M& m, int shift)
    {
        m._11 >>= shift;  m._12 >>= shift;  m._13 >>= shift;  m._14 >>= shift;
        m._21 >>= shift;  m._22 >>= shift;  m._23 >>= shift;  m._24 >>= shift;
        m._31 >>= shift;  m._32 >>= shift;  m._33 >>= shift;  m._34 >>= shift;
        m._41 >>= shift;  m._42 >>= shift;  m._43 >>= shift;  m._44 >>= shift;
    }
}


void smZeroMatrix(smMATRIX& m)
{
    ZeroMatrixImpl(m);
}


void smIdentityMatrix(smMATRIX& m)
{
    IdentityMatrixImpl(m, fONE);
}


void smMatrixMult(smMATRIX& m, smMATRIX& a, smMATRIX& b)
{
    Kernels().multiplyFixed4((const int*)&a, (const int*)&b, (int*)&m, FLOATNS);
}


void smMatrixMult2(smMATRIX& m, smMATRIX& a, smMATRIX& b)
{
    Kernels().multiplyFixed4((const int*)&b, (const int*)&a, (int*)&m, FLOATNS);
}


void smRotateXMatrix(smMATRIX& m, int rads)
{
    RotateXImpl(m, GetCos[rads] >> FLOATDS, GetSin[rads] >> FLOATDS);
}


void smRotateYMatrix(smMATRIX& m, int rads)
{
    RotateYImpl(m, GetCos[rads] >> FLOATDS, GetSin[rads] >> FLOATDS);
}


void smRotateZMatrix(smMATRIX& m, int rads)
{
    RotateZImpl(m, GetCos[rads] >> FLOATDS, GetSin[rads] >> FLOATDS);
}


void smTranslateMatrix(smMATRIX& m, int x, int y, int z)
{
    TranslateMatrixImpl(m, x, y, z, FLOATNS);
}


void smMatrixShift(smMATRIX& m, int shift)
{
    MatrixShiftImpl(m, shift);
}

int smMatrixInvert(smMATRIX& q, smMATRIX& a)
{
    if (abs(a._44 - fONE) > 1)
        return FALSE;
    if (abs(a._14) > 1 || abs(a._24) > 1 || abs(a._34) > 1)
        return FALSE;


    int fDetInv = ((a._11 * ((a._22 * a._33 - a._23 * a._32) >> FLOATNS)) -
        (a._12 * ((a._21 * a._33 - a._23 * a._31) >> FLOATNS)) +
        (a._13 * ((a._21 * a._32 - a._22 * a._31) >> FLOATNS))) >> FLOATNS;

    if (fDetInv)
        fDetInv = (fONE << FLOATNS) / fDetInv;


    q._11 = (fDetInv * ((a._22 * a._33 - a._23 * a._32) >> FLOATNS) >> FLOATNS);
    q._12 = -(fDetInv * ((a._12 * a._33 - a._13 * a._32) >> FLOATNS) >> FLOATNS);
    q._13 = (fDetInv * ((a._12 * a._23 - a._13 * a._22) >> FLOATNS) >> FLOATNS);
    q._14 = 0;

    q._21 = -(fDetInv * ((a._21 * a._33 - a._23 * a._31) >> FLOATNS) >> FLOATNS);
    q._22 = (fDetInv * ((a._11 * a._33 - a._13 * a._31) >> FLOATNS) >> FLOATNS);
    q._23 = -(fDetInv * ((a._11 * a._23 - a._13 * a._21) >> FLOATNS) >> FLOATNS);
    q._24 = 0;

    q._31 = (fDetInv * ((a._21 * a._32 - a._22 * a._31) >> FLOATNS) >> FLOATNS);
    q._32 = -(fDetInv * ((a._11 * a._32 - a._12 * a._31) >> FLOATNS) >> FLOATNS);
    q._33 = (fDetInv * ((a._11 * a._22 - a._12 * a._21) >> FLOATNS) >> FLOATNS);
    q._34 = 0;

    q._41 = -((a._41 * q._11 + a._42 * q._21 + a._43 * q._31) >> FLOATNS);
    q._42 = -((a._41 * q._12 + a._42 * q._22 + a._43 * q._32) >> FLOATNS);
    q._43 = -((a._41 * q._13 + a._42 * q._23 + a._43 * q._33) >> FLOATNS);
    q._44 = fONE;

    return TRUE;
}


void smMatrixFromQuaternion(smMATRIX& mat, float x, float y, float z, float w)
{
    int xx = (int)(x * x * fONE);
    int yy = (int)(y * y * fONE);
    int zz = (int)(z * z * fONE);
    int xy = (int)(x * y * fONE);
    int xz = (int)(x * z * fONE);
    int yz = (int)(y * z * fONE);
    int wx = (int)(w * x * fONE);
    int wy = (int)(w * y * fONE);
    int wz = (int)(w * z * fONE);

    mat._11 = fONE - 2 * (yy + zz);
    mat._12 = 2 * (xy - wz);
    mat._13 = 2 * (xz + wy);

    mat._21 = 2 * (xy + wz);
    mat._22 = fONE - 2 * (xx + zz);
    mat._23 = 2 * (yz - wx);

    mat._31 = 2 * (xz - wy);
    mat._32 = 2 * (yz + wx);
    mat._33 = fONE - 2 * (xx + yy);

    mat._14 = mat._24 = mat._34 = 0;
    mat._41 = mat._42 = mat._43 = 0;
    mat._44 = fONE;
}


void smQuaternionMult(int& Qx, int& Qy, int& Qz, int& Qw,
                      int Ax, int Ay, int Az, int Aw,
                      int Bx, int By, int Bz, int Bw)
{
    int Dx = (Bw * Ax + Bx * Aw + By * Az + Bz * Ay) >> FLOATNS;
    int Dy = (Bw * Ay + By * Aw + Bz * Ax + Bx * Az) >> FLOATNS;
    int Dz = (Bw * Az + Bz * Aw + Bx * Ay + By * Ax) >> FLOATNS;
    int Dw = (Bw * Aw + Bx * Ax + By * Ay + Bz * Az) >> FLOATNS;

    Qx = Dx;
    Qy = Dy;
    Qz = Dz;
    Qw = Dw;
}


void smQuaternionFromAxis(float& x, float& y, float& z, float& w)
{
    double a, b, c, d;

    double fHalfAngle = w / 2;
    double sn = sin(fHalfAngle);
    d = cos(fHalfAngle);

    a = sn * x;
    b = sn * y;
    c = sn * z;

    x = (float)a;
    y = (float)b;
    z = (float)c;
    w = (float)d;
}

void smDQuaternionFromAxis(double& x, double& y, double& z, double& w)
{
    double a, b, c, d;

    double fHalfAngle = w / 2;
    double sn = sin(fHalfAngle);
    d = cos(fHalfAngle);

    a = sn * x;
    b = sn * y;
    c = sn * z;

    x = a;
    y = b;
    z = c;
    w = d;
}


VOID D3DMath_QuaternionSlerp(FLOAT& Qx, FLOAT& Qy, FLOAT& Qz, FLOAT& Qw, FLOAT Ax, FLOAT Ay, FLOAT Az, FLOAT Aw,
                             FLOAT Bx, FLOAT By, FLOAT Bz, FLOAT Bw, FLOAT fAlpha)
{
    FLOAT fScale1;
    FLOAT fScale2;


    FLOAT fCosTheta = Ax * Bx + Ay * By + Az * Bz + Aw * Bw;

    if (fCosTheta < 0.0f)
    {
        Ax = -Ax;
        Ay = -Ay;
        Az = -Az;
        Aw = -Aw;
        fCosTheta = -fCosTheta;
    }

    if (fCosTheta + 1.0f > 0.05f)
    {
        if (1.0f - fCosTheta < 0.05f)
        {
            fScale1 = 1.0f - fAlpha;
            fScale2 = fAlpha;
        }
        else
        {
            FLOAT fTheta = (FLOAT)acos(fCosTheta);
            FLOAT fSinTheta = (FLOAT)sin(fTheta);

            fScale1 = (FLOAT)sin(fTheta * (1.0f - fAlpha)) / fSinTheta;
            fScale2 = (FLOAT)sin(fTheta * fAlpha) / fSinTheta;
        }
    }
    else
    {
        Bx = -Ay;
        By = Ax;
        Bz = -Aw;
        Bw = Az;
        fScale1 = (FLOAT)sin(g_PI * (0.5f - fAlpha));
        fScale2 = (FLOAT)sin(g_PI * fAlpha);
    }

    Qx = fScale1 * Ax + fScale2 * Bx;
    Qy = fScale1 * Ay + fScale2 * By;
    Qz = fScale1 * Az + fScale2 * Bz;
    Qw = fScale1 * Aw + fScale2 * Bw;
}


void smMatrixFromDMatrix(smMATRIX& m, smDMATRIX& d)
{
    m._11 = (int)(d._11 * fONE);
    m._12 = (int)(d._12 * fONE);
    m._13 = (int)(d._13 * fONE);
    m._14 = (int)(d._14 * fONE);

    m._21 = (int)(d._21 * fONE);
    m._22 = (int)(d._22 * fONE);
    m._23 = (int)(d._23 * fONE);
    m._24 = (int)(d._24 * fONE);

    m._31 = (int)(d._31 * fONE);
    m._32 = (int)(d._32 * fONE);
    m._33 = (int)(d._33 * fONE);
    m._34 = (int)(d._34 * fONE);

    m._41 = (int)(d._41 * fONE);
    m._42 = (int)(d._42 * fONE);
    m._43 = (int)(d._43 * fONE);
    m._44 = (int)(d._44 * fONE);
}

void smDZeroMatrix(smDMATRIX& m)
{
    ZeroMemory(&m, sizeof(smDMATRIX));
}

void smDIdentityMatrix(smDMATRIX& m)
{
    m._11 = 1;
    m._12 = 0;
    m._13 = 0;
    m._14 = 0;
    m._21 = 0;
    m._22 = 1;
    m._23 = 0;
    m._24 = 0;
    m._31 = 0;
    m._32 = 0;
    m._33 = 1;
    m._34 = 0;
    m._41 = 0;
    m._42 = 0;
    m._43 = 0;
    m._44 = 1;
}


void smDRotateXMatrix(smDMATRIX& m, int rads)
{
    double cosine, sine;

    cosine = dbGetCos[rads];
    sine = dbGetSin[rads];

    m._22 = cosine;
    m._23 = sine;
    m._32 = -sine;
    m._33 = cosine;
}


void smDRotateYMatrix(smDMATRIX& m, int rads)
{
    double cosine, sine;

    cosine = dbGetCos[rads];
    sine = dbGetSin[rads];

    m._11 = cosine;
    m._13 = -sine;
    m._31 = sine;
    m._33 = cosine;
}


void smDRotateZMatrix(smDMATRIX& m, int rads)
{
    double cosine, sine;

    cosine = dbGetCos[rads];
    sine = dbGetSin[rads];

    m._11 = cosine;
    m._12 = sine;
    m._21 = -sine;
    m._22 = cosine;
}


void smDTranslateMatrix(smDMATRIX& m, float x, float y, float z)
{
    m._41 = x;
    m._42 = y;
    m._43 = z;
}


void smDMatrixMult(smDMATRIX& m, smDMATRIX& a, smDMATRIX& b)
{
    Kernels().multiplyRowMajor4d((const double*)&a, (const double*)&b, (double*)&m);
}


void smDMatrixFromQuaternion(smDMATRIX& mat, double x, double y, double z, double w)
{
    double xx = x * x;
    double yy = y * y;
    double zz = z * z;
    double xy = x * y;
    double xz = x * z;
    double yz = y * z;
    double wx = w * x;
    double wy = w * y;
    double wz = w * z;

    mat._11 = 1 - 2 * (yy + zz);
    mat._12 = 2 * (xy - wz);
    mat._13 = 2 * (xz + wy);

    mat._21 = 2 * (xy + wz);
    mat._22 = 1 - 2 * (xx + zz);
    mat._23 = 2 * (yz - wx);

    mat._31 = 2 * (xz - wy);
    mat._32 = 2 * (yz + wx);
    mat._33 = 1 - 2 * (xx + yy);

    mat._14 = mat._24 = mat._34 = 0;
    mat._41 = mat._42 = mat._43 = 0;
    mat._44 = 1;
}


void smDQuaternionFromMatrix(FLOAT& x, FLOAT& y, FLOAT& z, FLOAT& w, smDMATRIX& mat)
{
    if (mat._11 + mat._22 + mat._33 > 0.0f)
    {
        FLOAT s = (FLOAT)sqrt(mat._11 + mat._22 + mat._33 + mat._44);

        x = (FLOAT)((mat._23 - mat._32) / (2 * s));
        y = (FLOAT)((mat._31 - mat._13) / (2 * s));
        z = (FLOAT)((mat._12 - mat._21) / (2 * s));
        w = 0.5f * s;
    }
    else
    {
    }
    FLOAT xx = x * x;
    FLOAT yy = y * y;
    FLOAT zz = z * z;
    FLOAT xy = x * y;
    FLOAT xz = x * z;
    FLOAT yz = y * z;
    FLOAT wx = w * x;
    FLOAT wy = w * y;
    FLOAT wz = w * z;

    mat._11 = 1 - 2 * (yy + zz);
    mat._12 = 2 * (xy - wz);
    mat._13 = 2 * (xz + wy);

    mat._21 = 2 * (xy + wz);
    mat._22 = 1 - 2 * (xx + zz);
    mat._23 = 2 * (yz - wx);

    mat._31 = 2 * (xz - wy);
    mat._32 = 2 * (yz + wx);
    mat._33 = 1 - 2 * (xx + yy);

    mat._14 = mat._24 = mat._34 = 0.0f;
    mat._41 = mat._42 = mat._43 = 0.0f;
    mat._44 = 1.0f;
}


void smEZeroMatrix(smEMATRIX& m)
{
    ZeroMatrixImpl(m);
}


void smEIdentityMatrix(smEMATRIX& m)
{
    IdentityMatrixImpl(m, wfONE);
}


void smEMatrixMult(smEMATRIX& m, smEMATRIX& a, smEMATRIX& b)
{
    Kernels().multiplyFixed4((const int*)&a, (const int*)&b, (int*)&m, wFLOATS);
}


void smEMatrixMult2(smEMATRIX& m, smEMATRIX& a, smEMATRIX& b)
{
    Kernels().multiplyFixed4((const int*)&b, (const int*)&a, (int*)&m, wFLOATS);
}


void smERotateXMatrix(smEMATRIX& m, int rads)
{
    RotateXImpl(m, sdGetCos[rads], sdGetSin[rads]);
}


void smERotateYMatrix(smEMATRIX& m, int rads)
{
    RotateYImpl(m, sdGetCos[rads], sdGetSin[rads]);
}


void smERotateZMatrix(smEMATRIX& m, int rads)
{
    RotateZImpl(m, sdGetCos[rads], sdGetSin[rads]);
}


void smETranslateMatrix(smEMATRIX& m, int x, int y, int z)
{
    TranslateMatrixImpl(m, x, y, z, wSHIFT_FLOAT);
}


void smEMatrixShift(smEMATRIX& m, int shift)
{
    MatrixShiftImpl(m, shift);
}


void smFZeroMatrix(smFMATRIX& m)
{
    ZeroMemory(&m, sizeof(smFMATRIX));
}

void smFIdentityMatrix(smFMATRIX& m)
{
    m._11 = 1;
    m._12 = 0;
    m._13 = 0;
    m._14 = 0;
    m._21 = 0;
    m._22 = 1;
    m._23 = 0;
    m._24 = 0;
    m._31 = 0;
    m._32 = 0;
    m._33 = 1;
    m._34 = 0;
    m._41 = 0;
    m._42 = 0;
    m._43 = 0;
    m._44 = 1;
}


HRESULT smFMatrixInvert(smFMATRIX& q, smFMATRIX& a)
{
    if (fabs(a._44 - 1.0f) > .001f)
        return E_INVALIDARG;
    if (fabs(a._14) > .001f || fabs(a._24) > .001f || fabs(a._34) > .001f)
        return E_INVALIDARG;

    FLOAT fDetInv = 1.0f / (a._11 * (a._22 * a._33 - a._23 * a._32) -
        a._12 * (a._21 * a._33 - a._23 * a._31) +
        a._13 * (a._21 * a._32 - a._22 * a._31));

    q._11 = fDetInv * (a._22 * a._33 - a._23 * a._32);
    q._12 = -fDetInv * (a._12 * a._33 - a._13 * a._32);
    q._13 = fDetInv * (a._12 * a._23 - a._13 * a._22);
    q._14 = 0.0f;

    q._21 = -fDetInv * (a._21 * a._33 - a._23 * a._31);
    q._22 = fDetInv * (a._11 * a._33 - a._13 * a._31);
    q._23 = -fDetInv * (a._11 * a._23 - a._13 * a._21);
    q._24 = 0.0f;

    q._31 = fDetInv * (a._21 * a._32 - a._22 * a._31);
    q._32 = -fDetInv * (a._11 * a._32 - a._12 * a._31);
    q._33 = fDetInv * (a._11 * a._22 - a._12 * a._21);
    q._34 = 0.0f;

    q._41 = -(a._41 * q._11 + a._42 * q._21 + a._43 * q._31);
    q._42 = -(a._41 * q._12 + a._42 * q._22 + a._43 * q._32);
    q._43 = -(a._41 * q._13 + a._42 * q._23 + a._43 * q._33);
    q._44 = 1.0f;

    return S_OK;
}


void smFRotateXMatrix(smFMATRIX& m, int rads)
{
    float cosine, sine;

    cosine = (float)dbGetCos[rads];
    sine = (float)dbGetSin[rads];

    m._22 = cosine;
    m._23 = sine;
    m._32 = -sine;
    m._33 = cosine;
}


void smFRotateYMatrix(smFMATRIX& m, int rads)
{
    float cosine, sine;

    cosine = (float)dbGetCos[rads];
    sine = (float)dbGetSin[rads];

    m._11 = cosine;
    m._13 = -sine;
    m._31 = sine;
    m._33 = cosine;
}


void smFRotateZMatrix(smFMATRIX& m, int rads)
{
    float cosine, sine;

    cosine = (float)dbGetCos[rads];
    sine = (float)dbGetSin[rads];

    m._11 = cosine;
    m._12 = sine;
    m._21 = -sine;
    m._22 = cosine;
}


void smFTranslateMatrix(smFMATRIX& m, float x, float y, float z)
{
    m._41 = x;
    m._42 = y;
    m._43 = z;
}


void smFMatrixMult(smFMATRIX& m, smFMATRIX& a, smFMATRIX& b)
{
    Kernels().multiplyRowMajor4fFromZero((const float*)&a, (const float*)&b, (float*)&m);
}

void smFMatrixFromQuaternion(smFMATRIX& mat, float x, float y, float z, float w)
{
    float xx = x * x;
    float yy = y * y;
    float zz = z * z;
    float xy = x * y;
    float xz = x * z;
    float yz = y * z;
    float wx = w * x;
    float wy = w * y;
    float wz = w * z;

    mat._11 = 1 - 2 * (yy + zz);
    mat._12 = 2 * (xy - wz);
    mat._13 = 2 * (xz + wy);

    mat._21 = 2 * (xy + wz);
    mat._22 = 1 - 2 * (xx + zz);
    mat._23 = 2 * (yz - wx);

    mat._31 = 2 * (xz - wy);
    mat._32 = 2 * (yz + wx);
    mat._33 = 1 - 2 * (xx + yy);

    mat._14 = mat._24 = mat._34 = 0;
    mat._41 = mat._42 = mat._43 = 0;
    mat._44 = 1;
}


void smFQuaternionFromMatrix(FLOAT& x, FLOAT& y, FLOAT& z, FLOAT& w, smFMATRIX& mat)
{
    if (mat._11 + mat._22 + mat._33 > 0.0f)
    {
        FLOAT s = (FLOAT)sqrt(mat._11 + mat._22 + mat._33 + mat._44);

        x = (FLOAT)((mat._23 - mat._32) / (2 * s));
        y = (FLOAT)((mat._31 - mat._13) / (2 * s));
        z = (FLOAT)((mat._12 - mat._21) / (2 * s));
        w = 0.5f * s;
    }
    else
    {
    }
    FLOAT xx = x * x;
    FLOAT yy = y * y;
    FLOAT zz = z * z;
    FLOAT xy = x * y;
    FLOAT xz = x * z;
    FLOAT yz = y * z;
    FLOAT wx = w * x;
    FLOAT wy = w * y;
    FLOAT wz = w * z;

    mat._11 = 1 - 2 * (yy + zz);
    mat._12 = 2 * (xy - wz);
    mat._13 = 2 * (xz + wy);

    mat._21 = 2 * (xy + wz);
    mat._22 = 1 - 2 * (xx + zz);
    mat._23 = 2 * (yz - wx);

    mat._31 = 2 * (xz - wy);
    mat._32 = 2 * (yz + wx);
    mat._33 = 1 - 2 * (xx + yy);

    mat._14 = mat._24 = mat._34 = 0.0f;
    mat._41 = mat._42 = mat._43 = 0.0f;
    mat._44 = 1.0f;
}

void smMatrixFromFMatrix(smMATRIX& m, smFMATRIX& d)
{
    Kernels().floatToFixed16((const float*)&d, (int*)&m, (float)fONE);
}

void smFMatrixFromMatrix(smFMATRIX& m, smMATRIX& d)
{
    Kernels().fixedToFloat16((const int*)&d, (float*)&m, (float)fONE);
}


void smFMatrixFromDMatrix(smFMATRIX& m, smDMATRIX& d)
{
    m._11 = (float)d._11;
    m._12 = (float)d._12;
    m._13 = (float)d._13;
    m._14 = (float)d._14;

    m._21 = (float)d._21;
    m._22 = (float)d._22;
    m._23 = (float)d._23;
    m._24 = (float)d._24;

    m._31 = (float)d._31;
    m._32 = (float)d._32;
    m._33 = (float)d._33;
    m._34 = (float)d._34;

    m._41 = (float)d._41;
    m._42 = (float)d._42;
    m._43 = (float)d._43;
    m._44 = (float)d._44;
}


int smEMatrixInvert(smEMATRIX& q, smEMATRIX& a)
{
    if (abs(a._44 - wfONE) > 1)
        return FALSE;
    if (abs(a._14) > 1 || abs(a._24) > 1 || abs(a._34) > 1)
        return FALSE;

    int fDetInv = (wfONE << wFLOATS) /
    ((a._11 * ((a._22 * a._33 - a._23 * a._32) >> wFLOATS) -
        a._12 * ((a._21 * a._33 - a._23 * a._31) >> wFLOATS) +
        a._13 * ((a._21 * a._32 - a._22 * a._31) >> wFLOATS)) >> wFLOATS);


    q._11 = (fDetInv * ((a._22 * a._33 - a._23 * a._32) >> wFLOATS) >> wFLOATS);
    q._12 = -(fDetInv * ((a._12 * a._33 - a._13 * a._32) >> wFLOATS) >> wFLOATS);
    q._13 = (fDetInv * ((a._12 * a._23 - a._13 * a._22) >> wFLOATS) >> wFLOATS);
    q._14 = 0;

    q._21 = -(fDetInv * ((a._21 * a._33 - a._23 * a._31) >> wFLOATS) >> wFLOATS);
    q._22 = (fDetInv * ((a._11 * a._33 - a._13 * a._31) >> wFLOATS) >> wFLOATS);
    q._23 = -(fDetInv * ((a._11 * a._23 - a._13 * a._21) >> wFLOATS) >> wFLOATS);
    q._24 = 0;

    q._31 = (fDetInv * ((a._21 * a._32 - a._22 * a._31) >> wFLOATS) >> wFLOATS);
    q._32 = -(fDetInv * ((a._11 * a._32 - a._12 * a._31) >> wFLOATS) >> wFLOATS);
    q._33 = (fDetInv * ((a._11 * a._22 - a._12 * a._21) >> wFLOATS) >> wFLOATS);
    q._34 = 0;

    q._41 = -((a._41 * q._11 + a._42 * q._21 + a._43 * q._31) >> wFLOATS);
    q._42 = -((a._41 * q._12 + a._42 * q._22 + a._43 * q._32) >> wFLOATS);
    q._43 = -((a._41 * q._13 + a._42 * q._23 + a._43 * q._33) >> wFLOATS);
    q._44 = wfONE;

    return TRUE;
}

#define		ANG45		(ANGLE_90/2)
#define		ANG90		ANGLE_90
#define		ANG180		ANGLE_180
#define		ANG270		ANGLE_270
#define		ANG360		ANGLE_360

#define SH_ANGF_SFLOAT	(5+FLOATNS)

int	GeoResult_X;
int	GeoResult_Y;
int	GeoResult_Z;


bool PointInTri(float a1, float a2, float a3, float b1, float b2, float b3, float mouseX, float mouseY)
{
	bool abVert = false, bcVert = false, caVert = false;

	float   m1, m2, m3;
	float   bb1, bb2, bb3;
	bool    direction;
	int     inside = 0;



	if((a2 - a1) != 0.0f)
	{
		m1 = (b2 - b1) / (a2 - a1);
		bb1 = (b1)-(m1*a1);
	}
	else if((a2 - a1) == 0.0f)
		abVert = true;

	if((a3 - a2) != 0.0f)
	{
		m2 = (b3 - b2) / (a3 - a2);
		bb2 = (b2)-(m2*a2);
	}
	else if((a3 - a2) == 0.0f)
		bcVert = true;

	if((a1 - a3) != 0.0f)
	{
		m3 = (b1 - b3) / (a1 - a3);
		bb3 = (b3)-(m3*a3);
	}
	else if((a1 - a3) == 0.0f)
		caVert = true;


	float centerX = (a1 + a2 + a3) / 3;
	float centerY = (b1 + b2 + b3) / 3;


	if((m1*centerX) + bb1 - centerY >= 0)
		direction = true;
	else
		direction = false;

	if(abVert == true)
	{
		if((a1 < mouseX) && (a1 < centerX))
			inside++;
		else if((a1 > mouseX) && (a1 > centerX))
			inside++;
	}
	else
	{
		if(direction == true)
		{
			if((m1*mouseX) + bb1 - mouseY >= 0)

				inside++;
		}
		else if(direction == false)
		{
			if((m1*mouseX) + bb1 - mouseY <= 0)

				inside++;
		}
	}

	if((m2*centerX) + bb2 - centerY >= 0)
		direction = true;
	else
		direction = false;

	if(bcVert == true)
	{
		if(a2 < mouseX && a2 < centerX)
			inside++;
		else if(a2 > mouseX && a2 > centerX)
			inside++;
	}
	else
	{

		if(direction == true)
		{
			if((m2*mouseX) + bb2 - mouseY >= 0)

				inside++;
		}
		else if(direction == false)
		{

			if((m2*mouseX) + bb2 - mouseY <= 0)
				inside++;
		}
	}

	if((m3*centerX) + bb3 - centerY >= 0)
		direction = true;
	else
		direction = false;

	if(caVert == true)
	{
		if(a3 < mouseX && a3 < centerX)
			inside++;
		else if(a3 > mouseX && a3 > centerX)
			inside++;
	}
	else
	{
		if(direction == true)
		{

			if((m3*mouseX) + bb3 - mouseY >= 0)
				inside++;
		}
		else if(direction == false)
		{

			if((m3*mouseX) + bb3 - mouseY <= 0)
				inside++;
		}
	}

	if(inside != 3)
		return false;


	return true;
}




POINT3D RotateLocation(int x, int y, int z, int AngX, int AngY, int AngZ)
{
	int i, j, k;
	int dx, dy, dz;

	int sinX, sinY, sinZ;
	int cosX, cosY, cosZ;

	AngX &= ANGLE_MASK;
	AngY &= ANGLE_MASK;
	AngZ &= ANGLE_MASK;

	sinX = sdGetSin[AngX] >> 2;
	sinY = sdGetSin[AngY] >> 2;
	sinZ = sdGetSin[AngZ] >> 2;
	cosX = sdGetCos[AngX] >> 2;
	cosY = sdGetCos[AngY] >> 2;
	cosZ = sdGetCos[AngZ] >> 2;


	i = (x * cosZ - y * sinZ) >> SH_ANGF_SFLOAT;
	j = (x * sinZ + y * cosZ) >> SH_ANGF_SFLOAT;
	k = z;


	dy = (j * cosX - k * sinX) >> SH_ANGF_SFLOAT;
	dz = (j * sinX + k * cosX) >> SH_ANGF_SFLOAT;
	k = dz;


	dx = (k * sinY + i * cosY) >> SH_ANGF_SFLOAT;
	dz = (k * cosY - i * sinY) >> SH_ANGF_SFLOAT;

	return {dx, dy, dz};
}

void GetMoveLocation(int x, int y, int z, int AngX, int AngY, int AngZ)
{
	const POINT3D result = RotateLocation(x, y, z, AngX, AngY, AngZ);
	GeoResult_X = result.x;
	GeoResult_Y = result.y;
	GeoResult_Z = result.z;
}


void smERotateXMatrixSin(smEMATRIX &m, int sine, int cosine)
{
	m._22 = cosine;
	m._23 = sine;
	m._32 = -sine;
	m._33 = cosine;
}


void smERotateYMatrixSin(smEMATRIX &m, int sine, int cosine)
{
	m._11 = cosine;
	m._13 = -sine;
	m._31 = sine;
	m._33 = cosine;
}


void smERotateZMatrixSin(smEMATRIX &m, int sine, int cosine)
{
	m._11 = cosine;
	m._12 = sine;
	m._21 = -sine;
	m._22 = cosine;
}


static void smFRotateXMatrixSin(smFMATRIX &m, float sine, float cosine)
{
	m._22 = cosine;
	m._23 = sine;
	m._32 = -sine;
	m._33 = cosine;
}


static void smFRotateYMatrixSin(smFMATRIX &m, float sine, float cosine)
{
	m._11 = cosine;
	m._13 = -sine;
	m._31 = sine;
	m._33 = cosine;
}


static void smFRotateZMatrixSin(smFMATRIX &m, float sine, float cosine)
{
	m._11 = cosine;
	m._12 = sine;
	m._21 = -sine;
	m._22 = cosine;
}

void smEMatrixFromFMatrix(smEMATRIX &m, smFMATRIX &d)
{
	m._11 = (int)(d._11 * 32768);
	m._12 = (int)(d._12 * 32768);
	m._13 = (int)(d._13 * 32768);
	m._14 = (int)(d._14 * 32768);

	m._21 = (int)(d._21 * 32768);
	m._22 = (int)(d._22 * 32768);
	m._23 = (int)(d._23 * 32768);
	m._24 = (int)(d._24 * 32768);

	m._31 = (int)(d._31 * 32768);
	m._32 = (int)(d._32 * 32768);
	m._33 = (int)(d._33 * 32768);
	m._34 = (int)(d._34 * 32768);

	m._41 = (int)(d._41 * 32768);
	m._42 = (int)(d._42 * 32768);
	m._43 = (int)(d._43 * 32768);
	m._44 = (int)(d._44 * 32768);
}




int MakeTraceMatrix(eCAMERA_TRACE *lpeTrace, int sx, int sy, int sz, int tx, int ty, int tz)
{
	double dx, dy, dz, du, dw;
	double wx, wy, wz, ww;
	float  fCosX, fCosY, fSinX, fSinY;

	smFMATRIX	fMat, fInvMat, fMatRotX, fMatRotY;

	dx = ((double)(tx - sx)) / fONE;
	dy = -((double)(ty - sy)) / fONE;
	dz = ((double)(tz - sz)) / fONE;

	wx = dx*dx;
	wy = dy*dy;
	wz = dz*dz;

	ww = wx + wz;
	dw = sqrt(ww);
	du = sqrt(ww + wy);

	fCosX = (float)(dw / du);
	fSinX = (float)(dy / du);
	if(dw == 0)
	{
		fCosY = 0.0f;
		fSinY = 1.0f;
	}
	else
	{
		fCosY = (float)(dz / dw);
		fSinY = (float)(dx / dw);
	}


	smFIdentityMatrix(fMatRotX);
	smFIdentityMatrix(fMatRotY);
	smFIdentityMatrix(fInvMat);

	smFRotateXMatrixSin(fMatRotX, fSinX, fCosX);
	smFRotateYMatrixSin(fMatRotY, fSinY, fCosY);

	smFMatrixMult(fMat, fMatRotX, fMatRotY);



	smFMatrixInvert(fInvMat, fMat);
	smEMatrixFromFMatrix(lpeTrace->eRotMatrix, fInvMat);

	lpeTrace->x = sx;
	lpeTrace->y = sy;
	lpeTrace->z = sz;

	lpeTrace->tx = tx;
	lpeTrace->ty = ty;
	lpeTrace->tz = tz;

	GetRadian3D(sx, sy, sz, tx, ty, tz);
	lpeTrace->AngX = (GeoResult_X)&ANGLE_MASK;
	lpeTrace->AngY = (GeoResult_Y)&ANGLE_MASK;


	return TRUE;
}

int TestTraceMatrix()
{
	int x, y, z;
	int tx, ty, tz;

	eCAMERA_TRACE	eTrace;

	tx = 100 * fONE;
	ty = 50 * fONE;
	tz = 300 * fONE;

	x = y = z = 0;

	MakeTraceMatrix(&eTrace, x, y, z, tx, ty, tz);

	smEMatrixShift(eTrace.eRotMatrix, 4);


	int rx, ry, rz;


	rx = tx * eTrace.eRotMatrix._11 +
		ty * eTrace.eRotMatrix._21 +
		tz * eTrace.eRotMatrix._31;

	ry = tx * eTrace.eRotMatrix._12 +
		ty * eTrace.eRotMatrix._22 +
		tz * eTrace.eRotMatrix._32;

	rz = tx * eTrace.eRotMatrix._13 +
		ty * eTrace.eRotMatrix._23 +
		tz * eTrace.eRotMatrix._33;


	rx /= 2048;
	ry /= 2048;
	rz /= 2048;

	double dx, dy, dz;
	dx = tx / fONE;
	dy = ty / fONE;
	dz = tz / fONE;

	x = (int)(sqrt(dx*dx + dy*dy + dz*dz)*fONE);






	return TRUE;
}



int CheckLocateBox(int sx, int sz, int tx, int tz, int size)
{
	int lx, lz;

	lx = abs(tx - sx);
	lz = abs(tz - sz);

	if(lx < size && lz < size) return 1;

	return FALSE;
}


void GetTraceAngle(POINT3D *posi, POINT3D *angle, int tx, int ty, int tz)
{
	GetRadian3D(posi->x, posi->y, posi->z, tx, ty, tz);

	GeoResult_Y = GetSubAngle(angle->y, GeoResult_Y);
	GeoResult_X = GetSubAngle(angle->x, (GeoResult_X & ANGLE_MASK));
}


int GetSubAngle(int a1, int a2)
{
	int	i;

	i = (a2 - a1);

	if(i > ANG180) i = -ANG360 + i;
	if(i <= -ANG180) i = ANG360 + i;

	return i;
}


void GetRadian3D(int x1, int y, int y1, int x2, int y_, int y2)
{
	int flag = 0;


	if(x1 > x2)
	{
		flag |= 0x0001;
		x1 ^= x2;
		x2 ^= x1;
		x1 ^= x2;
	}

	if(y1 > y2)
	{
		flag |= 0x0002;
		y1 ^= y2;
		y2 ^= y1;
		y1 ^= y2;
	}

	x2 -= (x1 - 1); y2 -= (y1 - 1);

	if(y2 > x2)
	{
		flag |= 0x0004;
		y2 ^= x2;
		x2 ^= y2;
		y2 ^= x2;
	}

	y2 <<= 8;
	y2 /= x2;
	x1 = (y2 * ANG45);
	x1 >>= 8;

	y2 = zDCos(x1) >> 8;

	if(!y2) y2 = 1;


	y1 = ((x2 << 8) / y2);

	x2 ^= x2;
	if(y > y_)
	{
		x2 |= 0x0001;
		y ^= y_;
		y_ ^= y;
		y ^= y_;
	}

	y2 = y_ - (y - 1);

	if(y2 > y1)
	{
		x2 |= 0x0002;
		y2 ^= y1;
		y1 ^= y2;
		y2 ^= y1;
	}

	switch(flag)
	{
		case 2:x1 += ANG90; break;
		case 3:x1 = ANG270 - x1; break;
		case 0:x1 = ANG90 - x1; break;
		case 1:x1 += ANG270; break;
		case 6:x1 = ANG180 - x1; break;
		case 7:x1 += ANG180; break;
		case 5:x1 = ANG360 - x1; break;
	}
	GeoResult_Y = x1;

	y2 <<= 8;
	y2 /= y1;
	x1 = (y2 * ANG45);
	x1 >>= 8;

	switch(x2)
	{
		case 3:x1 = (ANG90 - x1); break;
		case 0:x1 = (ANG360 - x1); break;
		case 2:x1 = (ANG270 + x1); break;
	}

	GeoResult_X = x1;
}


int GetRadian2D(int x1, int y1, int x2, int y2)
{

	int flag = 0;

	if(x1 > x2)
	{
		flag |= 0x0001;
		x1 ^= x2; x2 ^= x1; x1 ^= x2;
	}

	if(y1 > y2)
	{
		flag |= 0x0002;
		y1 ^= y2; y2 ^= y1; y1 ^= y2;
	}

	x2 -= (x1 - 1); y2 -= (y1 - 1);

	if(y2 > x2)
	{
		flag |= 0x0004;
		y2 ^= x2; x2 ^= y2; y2 ^= x2;
	}

	y2 <<= 8;
	y2 /= x2;
	x1 = (y2 * ANG45);
	x1 >>= 8;



	switch(flag)
	{
		case 2:x1 += ANG90; break;
		case 3:x1 = ANG270 - x1; break;
		case 0:x1 = ANG90 - x1; break;
		case 1:x1 += ANG270; break;
		case 6:x1 = ANG180 - x1; break;
		case 7:x1 += ANG180; break;
		case 5:x1 = ANG360 - x1; break;
	}
	return x1;
}


int GetDistance(int x1, int y, int y1, int x2, int y_, int y2)
{
	if(x1 > x2)
	{
		x1 ^= x2; x2 ^= x1; x1 ^= x2;
	}

	if(y1 > y2)
	{
		y1 ^= y2; y2 ^= y1; y1 ^= y2;
	}

	x2 -= (x1 - 1); y2 -= (y1 - 1);

	if(y2 > x2)
	{
		y2 ^= x2; x2 ^= y2; y2 ^= x2;
	}

	y2 <<= 8;
	y2 /= x2;
	x1 = (y2 * ANG45);
	x1 >>= 8;

	y2 = zDCos(x1) >> 8;

	if(!y2) y2 = 1;

	y1 = ((x2 << 8) / y2);


	if(y > y_)
	{
		y ^= y_; y_ ^= y; y ^= y_;
	}

	y2 = y_ - (y - 1);

	if(y2 > y1)
	{
		y2 ^= y1; y1 ^= y2; y2 ^= y1;
	}

	y2 <<= 8;
	y2 /= y1;
	x1 = (y2 * ANG45);
	x1 >>= 8;

	y2 = zDCos(x1) >> 8;
	if(!y2) y2 = 1;
	x2 = ((y1 << 8) / y2);

	return x2;

}

int SetNormal(POINT3D *p1, POINT3D *p2, POINT3D *p3, POINT3D *normal)
{
	float i, j, k, d;

	i = (float)(((p2->y - p1->y) * (p3->z - p1->z)) -
		((p2->z - p1->z) * (p3->y - p1->y)));

	j = (float)(((p2->z - p1->z) * (p3->x - p1->x)) -
		((p2->x - p1->x) * (p3->z - p1->z)));

	k = (float)(((p2->x - p1->x) * (p3->y - p1->y)) -
		((p2->y - p1->y) * (p3->x - p1->x)));


	d = (float)sqrt((double)((i * i) + (j * j) + (k * k)));
	i = (float)(i / d * 32767);
	j = (float)(j / d * 32767);
	k = (float)(k / d * 32767);

	normal->x = (int)i;
	normal->y = (int)j;
	normal->z = (int)k;

	return TRUE;
}

std::int32_t Priston::WorldToFixed(double value)
{
    const double fixed = value * fONE;
    if (!std::isfinite(fixed) || fixed < std::numeric_limits<std::int32_t>::min() ||
        fixed > std::numeric_limits<std::int32_t>::max())
        throw std::out_of_range("World coordinate exceeds game fixed-point range");
    return static_cast<std::int32_t>(fixed);
}

int GetRadian(int Rad)
{
	return (Rad & ANGLE_MASK);
}
