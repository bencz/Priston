#include "render/shared/VolumetricLighting.h"
#include "render/shared/AmbientOcclusion.h"
#include "render/shared/PointLightFalloff.h"

#include <algorithm>
#include <cmath>

namespace Priston::Render
{
bool BuildVolumetricConstants(const float viewProjection[16], const float camera[3],
    const float lightMatrices[3][16], const float coverage[3], const float toSun[3], const float sunlight[3],
    float groundHeight, unsigned int phase, int width, int height, int steps, VolumetricShaderConstants *constants)
{
    if(!constants || width <= 0 || height <= 0)
        return false;
    *constants = {};
    float relative[16];
    CameraRelativeMatrix(viewProjection, camera, relative);
    if(!InvertMatrix4(relative, constants->inverseViewProjection))
        return false;
    constants->cascadeCoverage[3] = static_cast<float>(phase % 8);
    std::copy_n(camera, 3, constants->camera);
    constants->sunlight[3] = kVolumetricDensity;
    constants->fog[0] = kVolumetricHeightFalloff;
    constants->fog[1] = groundHeight;
    constants->fog[2] = kVolumetricDistance;
    constants->depthSize[0] = static_cast<float>(width);
    constants->depthSize[1] = static_cast<float>(height);
    constants->depthSize[2] = 1.0f / static_cast<float>(width);
    constants->depthSize[3] = 1.0f / static_cast<float>(height);
    constants->toSun[1] = 1.0f;
    constants->toSun[3] = kVolumetricAnisotropy;
    if(!lightMatrices)
        return true;
    const double length = std::sqrt(double(toSun[0]) * toSun[0] + double(toSun[1]) * toSun[1] +
        double(toSun[2]) * toSun[2]);
    if(!(length > 1e-6))
        return false;
    for(int cascade = 0; cascade < 3; ++cascade)
    {
        std::copy_n(lightMatrices[cascade], 16, constants->lightViewProjection[cascade]);
        constants->cascadeCoverage[cascade] = coverage[cascade];
    }
    for(int axis = 0; axis < 3; ++axis)
    {
        constants->toSun[axis] = static_cast<float>(toSun[axis] / length);
        constants->sunlight[axis] = std::max(sunlight[axis], 0.0f) * kVolumetricIntensity;
    }
    constants->fog[3] = static_cast<float>(std::max(steps, 1));
    return true;
}

unsigned int SelectVolumetricLamps(const FramePointLights &candidates, const float viewProjection[16],
    const float camera[3], VolumetricShaderConstants *constants)
{
    if(!constants)
        return 0;
    // Frustum planes of the row-vector clip matrix (Gribb and Hartmann): column
    // j holds clip component j; Direct3D depth runs from 0 to w.
    const auto column = [viewProjection](int j, int i) { return viewProjection[i * 4 + j]; };
    float planes[6][4];
    for(int i = 0; i < 4; ++i)
    {
        planes[0][i] = column(3, i) + column(0, i);
        planes[1][i] = column(3, i) - column(0, i);
        planes[2][i] = column(3, i) + column(1, i);
        planes[3][i] = column(3, i) - column(1, i);
        planes[4][i] = column(2, i);
        planes[5][i] = column(3, i) - column(2, i);
    }
    struct Scored
    {
        float score;
        unsigned int index;
    };
    Scored scored[kMaxFramePointLights];
    unsigned int count = 0;
    for(unsigned int index = 0; index < std::min(candidates.count, kMaxFramePointLights); ++index)
    {
        const RenderPointLight &light = candidates.lights[index];
        const float *p = light.positionRange;
        if(!light.castsShadow || !(p[3] > 0.0f) || !std::isfinite(p[0]) || !std::isfinite(p[1]) ||
            !std::isfinite(p[2]) || !std::isfinite(p[3]))
            continue;
        const float strength = PointLightReferenceStrength(light);
        if(!(strength > 0.0f) || !std::isfinite(strength) ||
            std::max({light.color[0], light.color[1], light.color[2]}) <= 0.0f)
            continue;
        bool visible = true;
        for(const auto &plane : planes)
        {
            const float normal = std::sqrt(plane[0] * plane[0] + plane[1] * plane[1] + plane[2] * plane[2]);
            if(normal > 0.0f && (plane[0] * p[0] + plane[1] * p[1] + plane[2] * p[2] + plane[3]) / normal < -p[3])
                visible = false;
        }
        if(!visible)
            continue;
        const float dx = p[0] - camera[0], dy = p[1] - camera[1], dz = p[2] - camera[2];
        const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        scored[count++] = {strength * p[3] / std::max(distance, p[3]), index};
    }
    const unsigned int kept = std::min(count, kMaxVolumetricLamps);
    std::partial_sort(scored, scored + kept, scored + count,
        [](const Scored &a, const Scored &b) { return a.score > b.score || (a.score == b.score && a.index < b.index); });
    for(unsigned int slot = 0; slot < kMaxVolumetricLamps; ++slot)
    {
        std::fill_n(constants->lampPositionRange[slot], 4, 0.0f);
        std::fill_n(constants->lampColor[slot], 4, 0.0f);
    }
    for(unsigned int slot = 0; slot < kept; ++slot)
    {
        const RenderPointLight &light = candidates.lights[scored[slot].index];
        std::copy_n(light.positionRange, 4, constants->lampPositionRange[slot]);
        for(int channel = 0; channel < 3; ++channel)
            constants->lampColor[slot][channel] =
                std::max(light.color[channel], 0.0f) / 255.0f * 0.25f * kVolumetricLampIntensity;
        constants->lampColor[slot][3] = light.photometric ? std::max(light.sourceRadius, 1.0f) : 0.0f;
    }
    constants->lamps[0] = static_cast<float>(kept);
    return kept;
}
} // namespace Priston::Render
