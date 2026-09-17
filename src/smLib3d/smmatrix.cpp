#include "smd3d.h"

#ifndef PRISTON_CPU_X86_FAMILY
#if defined(_M_IX86) || defined(_M_X64) || defined(__i386__) || defined(__x86_64__)
#define PRISTON_CPU_X86_FAMILY 1
#else
#define PRISTON_CPU_X86_FAMILY 0
#endif
#endif

#if PRISTON_CPU_X86_FAMILY
#include <emmintrin.h>
#include <smmintrin.h>
#include <xmmintrin.h>
#endif

#include "core/CpuFeatures.h"

#if defined(_MSC_VER)
#define SM_FORCEINLINE __forceinline
#define SM_NOINLINE __declspec(noinline)
#define SM_TARGET_SSE41
#else
#define SM_FORCEINLINE inline
#define SM_NOINLINE
#define SM_TARGET_SSE41 __attribute__((target("sse4.1")))
#endif

namespace
{
    SM_FORCEINLINE void smFMatrixMultScalar(smFMATRIX& m, const smFMATRIX& a, const smFMATRIX& b)
    {
        const float* pA = (const float*)&a;
        const float* pB = (const float*)&b;
        float pM[16];

        ZeroMemory(pM, sizeof(smFMATRIX));

        for (WORD i = 0; i < 4; i++)
            for (WORD j = 0; j < 4; j++)
                for (WORD k = 0; k < 4; k++)
                    pM[4 * j + i] += pA[4 * j + k] * pB[4 * k + i];

        memcpy(&m, pM, sizeof(smFMATRIX));
    }

#if PRISTON_CPU_X86_FAMILY
    SM_FORCEINLINE void smFMatrixMultSse(smFMATRIX& m, const smFMATRIX& a, const smFMATRIX& b)
    {
        const float* pA = (const float*)&a;
        const float* pB = (const float*)&b;
        float* pM = (float*)&m;

        __m128 a0 = _mm_loadu_ps(pA + 0);
        __m128 a1 = _mm_loadu_ps(pA + 4);
        __m128 a2 = _mm_loadu_ps(pA + 8);
        __m128 a3 = _mm_loadu_ps(pA + 12);
        __m128 b0 = _mm_loadu_ps(pB + 0);
        __m128 b1 = _mm_loadu_ps(pB + 4);
        __m128 b2 = _mm_loadu_ps(pB + 8);
        __m128 b3 = _mm_loadu_ps(pB + 12);

        __m128 r0 = _mm_add_ps(
            _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a0, a0, _MM_SHUFFLE(0, 0, 0, 0)), b0),
                       _mm_mul_ps(_mm_shuffle_ps(a0, a0, _MM_SHUFFLE(1, 1, 1, 1)), b1)),
            _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a0, a0, _MM_SHUFFLE(2, 2, 2, 2)), b2),
                       _mm_mul_ps(_mm_shuffle_ps(a0, a0, _MM_SHUFFLE(3, 3, 3, 3)), b3)));

        __m128 r1 = _mm_add_ps(
            _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a1, a1, _MM_SHUFFLE(0, 0, 0, 0)), b0),
                       _mm_mul_ps(_mm_shuffle_ps(a1, a1, _MM_SHUFFLE(1, 1, 1, 1)), b1)),
            _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a1, a1, _MM_SHUFFLE(2, 2, 2, 2)), b2),
                       _mm_mul_ps(_mm_shuffle_ps(a1, a1, _MM_SHUFFLE(3, 3, 3, 3)), b3)));

        __m128 r2 = _mm_add_ps(
            _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a2, a2, _MM_SHUFFLE(0, 0, 0, 0)), b0),
                       _mm_mul_ps(_mm_shuffle_ps(a2, a2, _MM_SHUFFLE(1, 1, 1, 1)), b1)),
            _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a2, a2, _MM_SHUFFLE(2, 2, 2, 2)), b2),
                       _mm_mul_ps(_mm_shuffle_ps(a2, a2, _MM_SHUFFLE(3, 3, 3, 3)), b3)));

        __m128 r3 = _mm_add_ps(
            _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a3, a3, _MM_SHUFFLE(0, 0, 0, 0)), b0),
                       _mm_mul_ps(_mm_shuffle_ps(a3, a3, _MM_SHUFFLE(1, 1, 1, 1)), b1)),
            _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a3, a3, _MM_SHUFFLE(2, 2, 2, 2)), b2),
                       _mm_mul_ps(_mm_shuffle_ps(a3, a3, _MM_SHUFFLE(3, 3, 3, 3)), b3)));

        _mm_storeu_ps(pM + 0, r0);
        _mm_storeu_ps(pM + 4, r1);
        _mm_storeu_ps(pM + 8, r2);
        _mm_storeu_ps(pM + 12, r3);
    }
#endif

    SM_FORCEINLINE void smMatrixFromFMatrixScalar(smMATRIX& m, const smFMATRIX& d)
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

#if PRISTON_CPU_X86_FAMILY
    SM_FORCEINLINE void smMatrixFromFMatrixSse2(smMATRIX& m, const smFMATRIX& d)
    {
        const float* pD = (const float*)&d;
        int* pM = (int*)&m;
        __m128 scale = _mm_set1_ps((float)fONE);

        __m128 row0 = _mm_mul_ps(_mm_loadu_ps(pD + 0), scale);
        __m128 row1 = _mm_mul_ps(_mm_loadu_ps(pD + 4), scale);
        __m128 row2 = _mm_mul_ps(_mm_loadu_ps(pD + 8), scale);
        __m128 row3 = _mm_mul_ps(_mm_loadu_ps(pD + 12), scale);

        _mm_storeu_si128((__m128i*)(pM + 0), _mm_cvttps_epi32(row0));
        _mm_storeu_si128((__m128i*)(pM + 4), _mm_cvttps_epi32(row1));
        _mm_storeu_si128((__m128i*)(pM + 8), _mm_cvttps_epi32(row2));
        _mm_storeu_si128((__m128i*)(pM + 12), _mm_cvttps_epi32(row3));
    }
#endif

    SM_FORCEINLINE void smFMatrixFromMatrixScalar(smFMATRIX& m, const smMATRIX& d)
    {
        m._11 = ((float)d._11) / fONE;
        m._12 = ((float)d._12) / fONE;
        m._13 = ((float)d._13) / fONE;
        m._14 = ((float)d._14) / fONE;

        m._21 = ((float)d._21) / fONE;
        m._22 = ((float)d._22) / fONE;
        m._23 = ((float)d._23) / fONE;
        m._24 = ((float)d._24) / fONE;

        m._31 = ((float)d._31) / fONE;
        m._32 = ((float)d._32) / fONE;
        m._33 = ((float)d._33) / fONE;
        m._34 = ((float)d._34) / fONE;

        m._41 = ((float)d._41) / fONE;
        m._42 = ((float)d._42) / fONE;
        m._43 = ((float)d._43) / fONE;
        m._44 = ((float)d._44) / fONE;
    }

#if PRISTON_CPU_X86_FAMILY
    SM_FORCEINLINE void smFMatrixFromMatrixSse2(smFMATRIX& m, const smMATRIX& d)
    {
        const int* pD = (const int*)&d;
        float* pM = (float*)&m;
        __m128 scale = _mm_set1_ps(1.0f / (float)fONE);

        __m128 row0 = _mm_mul_ps(_mm_cvtepi32_ps(_mm_loadu_si128((const __m128i*)(pD + 0))), scale);
        __m128 row1 = _mm_mul_ps(_mm_cvtepi32_ps(_mm_loadu_si128((const __m128i*)(pD + 4))), scale);
        __m128 row2 = _mm_mul_ps(_mm_cvtepi32_ps(_mm_loadu_si128((const __m128i*)(pD + 8))), scale);
        __m128 row3 = _mm_mul_ps(_mm_cvtepi32_ps(_mm_loadu_si128((const __m128i*)(pD + 12))), scale);

        _mm_storeu_ps(pM + 0, row0);
        _mm_storeu_ps(pM + 4, row1);
        _mm_storeu_ps(pM + 8, row2);
        _mm_storeu_ps(pM + 12, row3);
    }
#endif

    SM_FORCEINLINE int smFixedDotRowColumn(const int* a, const int* b, int row, int column, int shift)
    {
        const int rowBase = row * 4;
        return ((a[rowBase + 0] * b[column + 0]) >> shift) +
            ((a[rowBase + 1] * b[column + 4]) >> shift) +
            ((a[rowBase + 2] * b[column + 8]) >> shift) +
            ((a[rowBase + 3] * b[column + 12]) >> shift);
    }

    SM_FORCEINLINE int smFixedDotColumnRow(const int* a, const int* b, int row, int column, int shift)
    {
        const int rowBase = row * 4;
        return ((a[column + 0] * b[rowBase + 0]) >> shift) +
            ((a[column + 4] * b[rowBase + 1]) >> shift) +
            ((a[column + 8] * b[rowBase + 2]) >> shift) +
            ((a[column + 12] * b[rowBase + 3]) >> shift);
    }

    SM_FORCEINLINE void smFixedMatrixMult(int* m, const int* a, const int* b, int shift)
    {
        int pM[16];
        for (int row = 0; row < 4; ++row)
        {
            const int rowBase = row * 4;
            pM[rowBase + 0] = smFixedDotRowColumn(a, b, row, 0, shift);
            pM[rowBase + 1] = smFixedDotRowColumn(a, b, row, 1, shift);
            pM[rowBase + 2] = smFixedDotRowColumn(a, b, row, 2, shift);
            pM[rowBase + 3] = smFixedDotRowColumn(a, b, row, 3, shift);
        }
        memcpy(m, pM, sizeof(pM));
    }

    SM_FORCEINLINE void smFixedMatrixMult2(int* m, const int* a, const int* b, int shift)
    {
        int pM[16];
        for (int row = 0; row < 4; ++row)
        {
            const int rowBase = row * 4;
            pM[rowBase + 0] = smFixedDotColumnRow(a, b, row, 0, shift);
            pM[rowBase + 1] = smFixedDotColumnRow(a, b, row, 1, shift);
            pM[rowBase + 2] = smFixedDotColumnRow(a, b, row, 2, shift);
            pM[rowBase + 3] = smFixedDotColumnRow(a, b, row, 3, shift);
        }
        memcpy(m, pM, sizeof(pM));
    }

#if PRISTON_CPU_X86_FAMILY
    SM_TARGET_SSE41 SM_FORCEINLINE int smHorizontalSumEpi32(__m128i value)
    {
        value = _mm_add_epi32(value, _mm_srli_si128(value, 8));
        value = _mm_add_epi32(value, _mm_srli_si128(value, 4));
        return _mm_cvtsi128_si32(value);
    }

    template <int Shift>
    SM_TARGET_SSE41 SM_FORCEINLINE int smFixedDotSse41(__m128i left, __m128i right)
    {
        __m128i product = _mm_mullo_epi32(left, right);
        product = _mm_srai_epi32(product, Shift);
        return smHorizontalSumEpi32(product);
    }

    template <int Shift>
    SM_TARGET_SSE41 SM_NOINLINE void smFixedMatrixMultSse41(int* m, const int* a, const int* b)
    {
        int pM[16];
        for (int row = 0; row < 4; ++row)
        {
            const int rowBase = row * 4;
            __m128i rowA = _mm_loadu_si128((const __m128i*)(a + rowBase));
            pM[rowBase + 0] = smFixedDotSse41<Shift>(rowA, _mm_set_epi32(b[12], b[8], b[4], b[0]));
            pM[rowBase + 1] = smFixedDotSse41<Shift>(rowA, _mm_set_epi32(b[13], b[9], b[5], b[1]));
            pM[rowBase + 2] = smFixedDotSse41<Shift>(rowA, _mm_set_epi32(b[14], b[10], b[6], b[2]));
            pM[rowBase + 3] = smFixedDotSse41<Shift>(rowA, _mm_set_epi32(b[15], b[11], b[7], b[3]));
        }
        memcpy(m, pM, sizeof(pM));
    }

    template <int Shift>
    SM_TARGET_SSE41 SM_NOINLINE void smFixedMatrixMult2Sse41(int* m, const int* a, const int* b)
    {
        int pM[16];
        __m128i colA0 = _mm_set_epi32(a[12], a[8], a[4], a[0]);
        __m128i colA1 = _mm_set_epi32(a[13], a[9], a[5], a[1]);
        __m128i colA2 = _mm_set_epi32(a[14], a[10], a[6], a[2]);
        __m128i colA3 = _mm_set_epi32(a[15], a[11], a[7], a[3]);
        for (int row = 0; row < 4; ++row)
        {
            const int rowBase = row * 4;
            __m128i rowB = _mm_loadu_si128((const __m128i*)(b + rowBase));
            pM[rowBase + 0] = smFixedDotSse41<Shift>(colA0, rowB);
            pM[rowBase + 1] = smFixedDotSse41<Shift>(colA1, rowB);
            pM[rowBase + 2] = smFixedDotSse41<Shift>(colA2, rowB);
            pM[rowBase + 3] = smFixedDotSse41<Shift>(colA3, rowB);
        }
        memcpy(m, pM, sizeof(pM));
    }
#endif

    SM_FORCEINLINE double smDDotRowColumn(const double* a, const double* b, int row, int column)
    {
        const int rowBase = row * 4;
        return a[rowBase + 0] * b[column + 0] +
            a[rowBase + 1] * b[column + 4] +
            a[rowBase + 2] * b[column + 8] +
            a[rowBase + 3] * b[column + 12];
    }

    SM_FORCEINLINE void smDMatrixMultScalar(smDMATRIX& m, const smDMATRIX& a, const smDMATRIX& b)
    {
        const double* pA = (const double*)&a;
        const double* pB = (const double*)&b;
        double pM[16];
        for (int row = 0; row < 4; ++row)
        {
            const int rowBase = row * 4;
            pM[rowBase + 0] = smDDotRowColumn(pA, pB, row, 0);
            pM[rowBase + 1] = smDDotRowColumn(pA, pB, row, 1);
            pM[rowBase + 2] = smDDotRowColumn(pA, pB, row, 2);
            pM[rowBase + 3] = smDDotRowColumn(pA, pB, row, 3);
        }
        memcpy(&m, pM, sizeof(pM));
    }
}


// smMATRIX and smEMATRIX have identical layouts (16 ints) and differ only in their
// fixed-point scale (fONE vs wfONE) and the trig table used. These templated helpers
// hold the one true implementation; the public smXxx / smEXxx wrappers below stay as
// distinct symbols (ABI preserved) and just call in with the right constants, so the
// generated code — and every result — is bit-identical to the former duplicates.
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
#if PRISTON_CPU_X86_FAMILY
    static const bool useSse41 = Priston::GetCpuFeatures().sse41;
    if (useSse41)
    {
        smFixedMatrixMultSse41<FLOATNS>((int*)&m, (const int*)&a, (const int*)&b);
        return;
    }
#endif

    smFixedMatrixMult((int*)&m, (const int*)&a, (const int*)&b, FLOATNS);
}


void smMatrixMult2(smMATRIX& m, smMATRIX& a, smMATRIX& b)
{
#if PRISTON_CPU_X86_FAMILY
    static const bool useSse41 = Priston::GetCpuFeatures().sse41;
    if (useSse41)
    {
        smFixedMatrixMult2Sse41<FLOATNS>((int*)&m, (const int*)&a, (const int*)&b);
        return;
    }
#endif

    smFixedMatrixMult2((int*)&m, (const int*)&a, (const int*)&b, FLOATNS);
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
    smDMatrixMultScalar(m, a, b);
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
#if PRISTON_CPU_X86_FAMILY
    static const bool useSse41 = Priston::GetCpuFeatures().sse41;
    if (useSse41)
    {
        smFixedMatrixMultSse41<wFLOATS>((int*)&m, (const int*)&a, (const int*)&b);
        return;
    }
#endif

    smFixedMatrixMult((int*)&m, (const int*)&a, (const int*)&b, wFLOATS);
}


void smEMatrixMult2(smEMATRIX& m, smEMATRIX& a, smEMATRIX& b)
{
#if PRISTON_CPU_X86_FAMILY
    static const bool useSse41 = Priston::GetCpuFeatures().sse41;
    if (useSse41)
    {
        smFixedMatrixMult2Sse41<wFLOATS>((int*)&m, (const int*)&a, (const int*)&b);
        return;
    }
#endif

    smFixedMatrixMult2((int*)&m, (const int*)&a, (const int*)&b, wFLOATS);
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
#if PRISTON_CPU_X86_FAMILY && (defined(_M_X64) || defined(__x86_64__))
    smFMatrixMultSse(m, a, b);
#elif PRISTON_CPU_X86_FAMILY
    static const bool useSse = Priston::GetCpuFeatures().sse;
    if (useSse)
    {
        smFMatrixMultSse(m, a, b);
        return;
    }

    smFMatrixMultScalar(m, a, b);
#else
    smFMatrixMultScalar(m, a, b);
#endif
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
#if PRISTON_CPU_X86_FAMILY && (defined(_M_X64) || defined(__x86_64__))
    smMatrixFromFMatrixSse2(m, d);
#elif PRISTON_CPU_X86_FAMILY
    static const bool useSse2 = Priston::GetCpuFeatures().sse2;
    if (useSse2)
    {
        smMatrixFromFMatrixSse2(m, d);
        return;
    }

    smMatrixFromFMatrixScalar(m, d);
#else
    smMatrixFromFMatrixScalar(m, d);
#endif
}

void smFMatrixFromMatrix(smFMATRIX& m, smMATRIX& d)
{
#if PRISTON_CPU_X86_FAMILY && (defined(_M_X64) || defined(__x86_64__))
    smFMatrixFromMatrixSse2(m, d);
#elif PRISTON_CPU_X86_FAMILY
    static const bool useSse2 = Priston::GetCpuFeatures().sse2;
    if (useSse2)
    {
        smFMatrixFromMatrixSse2(m, d);
        return;
    }

    smFMatrixFromMatrixScalar(m, d);
#else
    smFMatrixFromMatrixScalar(m, d);
#endif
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
