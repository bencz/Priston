#include "presentation/effects/math/MATRIX4.H"

// Independent reference: the original column-first write order matters when
// result aliases an input. Do not replace this with the production helper.
void EffectMatrixReference(const matrix4& a, const matrix4& b, matrix4* result)
{
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i)
            result->m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] +
                a.m[i][2] * b.m[2][j] + a.m[i][3] * b.m[3][j];
}
