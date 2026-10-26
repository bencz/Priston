#include "render/shared/VolumetricLighting.h"
#include "render/shared/AmbientOcclusion.h"
#include "render/shared/PointLightFalloff.h"
#include "presentation/environment/PhotometricDaylight.h"

#include <algorithm>
#include <cmath>

namespace Priston::Render
{
void VolumetricGrid(int width, int height, unsigned int *columns, unsigned int *rows)
{
    const int tile = std::max(8, (std::max(height, 1) + 63) / 64);
    *columns = static_cast<unsigned int>((std::max(width, 1) + tile - 1) / tile);
    *rows = static_cast<unsigned int>((std::max(height, 1) + tile - 1) / tile);
}

bool BuildVolumetricConstants(const float viewProjection[16], const float camera[3],
    const float previousViewProjection[16], const float previousCamera[3], const float lightMatrices[3][16],
    const float coverage[3], const float toSun[3], const float sunlight[3], float groundHeight, unsigned int phase,
    int width, int height, int slices, VolumetricShaderConstants *constants)
{
    if(!constants || width <= 0 || height <= 0 || slices <= 0)
        return false;
    *constants = {};
    float relative[16];
    CameraRelativeMatrix(viewProjection, camera, relative);
    if(!InvertMatrix4(relative, constants->inverseViewProjection))
        return false;
    if(previousViewProjection && previousCamera)
    {
        CameraRelativeMatrix(previousViewProjection, camera, constants->previousViewProjection);
        for(int axis = 0; axis < 3; ++axis)
            constants->previous[axis] = previousCamera[axis] - camera[axis];
        constants->previous[3] = 1.0f;
    }
    constants->cascadeCoverage[3] = static_cast<float>(phase % 8);
    std::copy_n(camera, 3, constants->camera);
    constants->sunlight[3] = kVolumetricDensity;
    constants->fog[0] = kVolumetricHeightFalloff;
    constants->fog[1] = groundHeight;
    constants->fog[2] = kVolumetricDistance;
    constants->fog[3] = kVolumetricFar;
    constants->depthSize[0] = static_cast<float>(width);
    constants->depthSize[1] = static_cast<float>(height);
    constants->depthSize[2] = 1.0f / static_cast<float>(width);
    constants->depthSize[3] = 1.0f / static_cast<float>(height);
    unsigned int columns = 0, rows = 0;
    VolumetricGrid(width, height, &columns, &rows);
    constants->grid[0] = static_cast<float>(columns);
    constants->grid[1] = static_cast<float>(rows);
    constants->grid[2] = static_cast<float>(slices);
    constants->grid[3] = std::log(kVolumetricFar / kVolumetricNear);
    constants->froxel[0] = kVolumetricNear;
    constants->froxel[1] = kVolumetricCurrentWeight;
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
    return true;
}

unsigned int SelectVolumetricLamps(const FramePointLights &candidates, const float viewProjection[16],
    const float camera[3], float lampRadiance, VolumetricShaderConstants *constants)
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
        std::fill_n(constants->lampShadow[slot], 4, 0.0f);
    }
    for(unsigned int slot = 0; slot < kept; ++slot)
    {
        const RenderPointLight &light = candidates.lights[scored[slot].index];
        std::copy_n(light.positionRange, 4, constants->lampPositionRange[slot]);
        // A photometric frame's classic lamp scatters the light it gives a
        // surface at its core distance.
        const float core = std::max(kVolumetricLampCore * light.positionRange[3], Presentation::Photometry::kLampMinimumDistance);
        const float photometricScale = lampRadiance * Presentation::Photometry::kLampReferenceDistance *
            Presentation::Photometry::kLampReferenceDistance / (core * core);
        for(int channel = 0; channel < 3; ++channel)
        {
            const float level = std::max(light.color[channel], 0.0f) / 255.0f;
            constants->lampColor[slot][channel] = 0.25f * kVolumetricLampIntensity *
                (lampRadiance > 0.0f && !light.photometric ?
                    std::pow(level, Presentation::Photometry::kLevelExponent) * photometricScale : level);
        }
        constants->lampColor[slot][3] = light.photometric ? std::max(light.sourceRadius, 1.0f) :
            -kVolumetricLampCore * light.positionRange[3];
    }
    constants->lamps[0] = static_cast<float>(kept);
    return kept;
}
} // namespace Priston::Render
