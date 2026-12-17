#include "render/shared/AmbientOcclusion.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace Priston::Render
{
void CameraRelativeMatrix(const float viewProjection[16], const float camera[3], float relative[16])
{
    std::copy(viewProjection, viewProjection + 16, relative);
    for(int row = 0; row < 4; ++row)
        relative[12 + row] = static_cast<float>(static_cast<double>(viewProjection[12 + row]) +
            static_cast<double>(viewProjection[row]) * camera[0] +
            static_cast<double>(viewProjection[4 + row]) * camera[1] +
            static_cast<double>(viewProjection[8 + row]) * camera[2]);
}

bool SameCameraView(const float leftWorld[16], const float rightWorld[16], const float camera[3])
{
    float left[16], right[16];
    CameraRelativeMatrix(leftWorld, camera, left);
    CameraRelativeMatrix(rightWorld, camera, right);
    for(int column = 0; column < 4; ++column)
    {
        float scale = 1e-6f;
        for(int row = 0; row < 4; ++row)
            scale = std::max({scale, std::fabs(left[column * 4 + row]), std::fabs(right[column * 4 + row])});
        for(int row = 0; row < 4; ++row)
            if(!(std::fabs(left[column * 4 + row] - right[column * 4 + row]) <= 0.005f * scale))
                return false;
    }
    return true;
}

bool InvertMatrix4(const float matrix[16], float inverse[16])
{
    double work[4][8] = {};
    for(int row = 0; row < 4; ++row)
    {
        for(int column = 0; column < 4; ++column)
            work[row][column] = matrix[column * 4 + row];
        work[row][4 + row] = 1.0;
    }
    for(int pivot = 0; pivot < 4; ++pivot)
    {
        int best = pivot;
        for(int row = pivot + 1; row < 4; ++row)
            if(std::fabs(work[row][pivot]) > std::fabs(work[best][pivot]))
                best = row;
        if(!(std::fabs(work[best][pivot]) > 1e-30))
            return false;
        if(best != pivot)
            for(int column = 0; column < 8; ++column)
                std::swap(work[pivot][column], work[best][column]);
        const double scale = 1.0 / work[pivot][pivot];
        for(int column = 0; column < 8; ++column)
            work[pivot][column] *= scale;
        for(int row = 0; row < 4; ++row)
        {
            if(row == pivot || work[row][pivot] == 0.0)
                continue;
            const double factor = work[row][pivot];
            for(int column = 0; column < 8; ++column)
                work[row][column] -= factor * work[pivot][column];
        }
    }
    for(int row = 0; row < 4; ++row)
        for(int column = 0; column < 4; ++column)
            inverse[column * 4 + row] = static_cast<float>(work[row][4 + column]);
    return true;
}

bool BuildAmbientOcclusionConstants(const float viewProjection[16], const float camera[3], int width, int height,
    const float *toSun, AmbientOcclusionShaderConstants *constants)
{
    if(!constants || width <= 0 || height <= 0)
        return false;
    *constants = {};
    // Camera-relative positions keep reconstruction precise far from the origin.
    CameraRelativeMatrix(viewProjection, camera, constants->viewProjection);
    if(!InvertMatrix4(constants->viewProjection, constants->inverseViewProjection))
        return false;
    // A perspective's homogeneous w depends on the depth alone: the inverse's columns, without the x and y terms of
    // its w (zero but for rounding).
    const float *inverse = constants->inverseViewProjection;
    for(int axis = 0; axis < 3; ++axis)
    {
        constants->reconstruction[0][axis] = inverse[12 + axis];
        constants->reconstruction[1][axis] = inverse[axis];
        constants->reconstruction[2][axis] = inverse[4 + axis];
        constants->reconstruction[3][axis] = inverse[8 + axis];
    }
    constants->reconstruction[0][3] = inverse[11];
    constants->reconstruction[1][3] = inverse[15];
    constants->depthSize[0] = static_cast<float>(width);
    constants->depthSize[1] = static_cast<float>(height);
    constants->depthSize[2] = 1.0f / static_cast<float>(width);
    constants->depthSize[3] = 1.0f / static_cast<float>(height);
    constants->occlusionParameters[0] = kAmbientOcclusionRadius;
    constants->occlusionParameters[1] = kAmbientOcclusionMaxScreenRadius * static_cast<float>(height);
    constants->occlusionParameters[2] = kAmbientOcclusionFadeStart;
    constants->occlusionParameters[3] = kAmbientOcclusionFadeEnd;
    if(toSun)
    {
        const double length = std::sqrt(double(toSun[0]) * toSun[0] + double(toSun[1]) * toSun[1] +
            double(toSun[2]) * toSun[2]);
        if(length > 1e-6)
        {
            for(int axis = 0; axis < 3; ++axis)
                constants->contactParameters[axis] = static_cast<float>(toSun[axis] / length);
            constants->contactParameters[3] = kContactShadowLength;
        }
    }
    constants->filterParameters[0] = kAmbientOcclusionDistanceTolerance;
    constants->filterParameters[1] = kContactShadowThickness;
    constants->filterParameters[2] = kContactShadowFadeEnd;
    return true;
}
} // namespace Priston::Render
