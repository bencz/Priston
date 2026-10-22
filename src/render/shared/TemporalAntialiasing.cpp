#include "render/shared/TemporalAntialiasing.h"
#include "render/shared/AmbientOcclusion.h"

#include <algorithm>
#include <cmath>

namespace Priston::Render
{
namespace
{
float Halton(unsigned int index, unsigned int base)
{
    float result = 0.0f, fraction = 1.0f;
    for(; index > 0; index /= base)
    {
        fraction /= static_cast<float>(base);
        result += fraction * static_cast<float>(index % base);
    }
    return result;
}
}

void TemporalJitter(unsigned int phase, int width, int height, float jitter[2])
{
    const unsigned int index = phase % kTemporalJitterPhases + 1;
    jitter[0] = width > 0 ? (Halton(index, 2) - 0.5f) * 2.0f / static_cast<float>(width) : 0.0f;
    jitter[1] = height > 0 ? (Halton(index, 3) - 0.5f) * 2.0f / static_cast<float>(height) : 0.0f;
}

namespace
{
// Camera-relative clip -> previous clip, both relative to this frame's camera.
bool Reprojection(const float current[16], const float previous[16], const float camera[3], float result[16])
{
    float currentRelative[16], previousRelative[16], inverse[16];
    CameraRelativeMatrix(current, camera, currentRelative);
    CameraRelativeMatrix(previous, camera, previousRelative);
    if(!InvertMatrix4(currentRelative, inverse))
        return false;
    for(int column = 0; column < 4; ++column)
        for(int row = 0; row < 4; ++row)
        {
            double sum = 0.0;
            for(int k = 0; k < 4; ++k)
                sum += static_cast<double>(previousRelative[k * 4 + row]) * inverse[column * 4 + k];
            result[column * 4 + row] = static_cast<float>(sum);
        }
    return true;
}
}

void ViewDepthParameters(const float viewProjection[16], float parameters[3])
{
    // A perspective camera's clip depth row is a*w + b: view depth w = b / (z - a).
    const float *m = viewProjection;
    parameters[0] = parameters[1] = parameters[2] = 0.0f;
    int axis = 0;
    for(int c = 1; c < 3; ++c)
        if(std::fabs(m[c * 4 + 3]) > std::fabs(m[axis * 4 + 3])) axis = c;
    if(std::fabs(m[axis * 4 + 3]) > 1e-6f)
    {
        const float a = m[axis * 4 + 2] / m[axis * 4 + 3];
        parameters[0] = a;
        parameters[1] = m[14] - a * m[15];
        parameters[2] = 1.0f;
    }
}

int MotionBlurTileSize(int height)
{
    return std::max(8, static_cast<int>(std::lround(kMotionBlurMaxRadius * static_cast<float>(height))));
}

bool BuildMotionBlurConstants(const float current[16], const float previous[16], const float camera[3],
    int width, int height, float shutter, unsigned int phase, MotionBlurShaderConstants *constants)
{
    if(!constants || width <= 0 || height <= 0)
        return false;
    *constants = {};
    if(!Reprojection(current, previous, camera, constants->reprojection))
        return false;
    constants->targetSize[0] = static_cast<float>(width);
    constants->targetSize[1] = static_cast<float>(height);
    constants->targetSize[2] = 1.0f / static_cast<float>(width);
    constants->targetSize[3] = 1.0f / static_cast<float>(height);
    const int tile = MotionBlurTileSize(height);
    constants->blurParameters[0] = shutter;
    constants->blurParameters[1] = static_cast<float>(tile);
    constants->blurParameters[2] = static_cast<float>(tile);
    ViewDepthParameters(current, constants->depthParameters);
    constants->depthParameters[3] = static_cast<float>(phase % kTemporalJitterPhases);
    return true;
}

bool BuildTemporalConstants(const float current[16], const float previous[16], const float camera[3],
    int width, int height, bool historyValid, TemporalShaderConstants *constants, const float jitter[2],
    int sourceWidth, int sourceHeight)
{
    if(!constants || width <= 0 || height <= 0)
        return false;
    *constants = {};
    if(!Reprojection(current, previous, camera, constants->reprojection))
        return false;
    constants->targetSize[0] = static_cast<float>(width);
    constants->targetSize[1] = static_cast<float>(height);
    constants->targetSize[2] = 1.0f / static_cast<float>(width);
    constants->targetSize[3] = 1.0f / static_cast<float>(height);
    constants->temporalParameters[0] = historyValid ? 1.0f : 0.0f;
    constants->temporalParameters[1] = kTemporalCurrentWeight;
    constants->temporalParameters[2] = kTemporalMovingWeight;
    constants->temporalParameters[3] = kTemporalFastMotionPixels;
    if(jitter)
    {
        // Clip x and y point right and up; pixels grow right and down.
        constants->jitter[0] = jitter[0] * 0.5f * static_cast<float>(sourceWidth > 0 ? sourceWidth : width);
        constants->jitter[1] = -jitter[1] * 0.5f * static_cast<float>(sourceHeight > 0 ? sourceHeight : height);
    }
    return true;
}
} // namespace Priston::Render
