#include "render/shared/DepthOfField.h"
#include "render/shared/TemporalAntialiasing.h"

#include <algorithm>
#include <cmath>

namespace Priston::Render
{
float DepthOfFieldRadius(float viewDepth, float focusDepth, int height)
{
    const float z = std::max(viewDepth, 1e-4f);
    const float farStart = std::max(focusDepth * kDepthOfFieldFarStart, kDepthOfFieldFarMinimum);
    const float background = kDepthOfFieldFarRadius * static_cast<float>(height) * std::max(1.0f - farStart / z, 0.0f);
    const float foreground = kDepthOfFieldNearRadius * static_cast<float>(height) *
        std::clamp(focusDepth * kDepthOfFieldNearStart / z - 1.0f, 0.0f, 1.0f);
    return background - foreground;
}

float DepthOfFieldAperture(float angle)
{
    constexpr float twoPi = 6.28318531f;
    const float sector = twoPi / static_cast<float>(kDepthOfFieldBlades);
    float local = std::fmod(angle - kDepthOfFieldBladeRotation, sector);
    if(local < 0.0f)
        local += sector;
    const float polygon = std::cos(0.5f * sector) / std::cos(local - 0.5f * sector);
    return polygon + (1.0f - polygon) * kDepthOfFieldRoundness;
}

std::vector<float> BuildDepthOfFieldSpiral()
{
    constexpr float twoPi = 6.28318531f;
    constexpr float goldenAngle = 2.39996323f;
    std::vector<float> texels(std::size_t(kDepthOfFieldSpiralEntries) * kTemporalJitterPhases * 4);
    float *texel = texels.data();
    for(unsigned int row = 0; row < kTemporalJitterPhases; ++row)
    {
        const float rotation = static_cast<float>(row) * (twoPi / kTemporalJitterPhases);
        for(int count = kDepthOfFieldMinSamples; count <= kDepthOfFieldMaxSamples; ++count)
            for(int index = 0; index < count; ++index, texel += 4)
            {
                const float angle = static_cast<float>(index) * goldenAngle + rotation;
                const float distance = std::sqrt((static_cast<float>(index) + 0.5f) / static_cast<float>(count));
                const float extent = DepthOfFieldAperture(angle) * distance;
                texel[0] = extent * std::cos(angle);
                texel[1] = extent * std::sin(angle);
                texel[2] = distance;
                texel[3] = 0.0f;
            }
    }
    return texels;
}

int DepthOfFieldTileSize(int height)
{
    return std::max(4, static_cast<int>(std::ceil(kDepthOfFieldNearRadius * static_cast<float>(height) * 0.5f)));
}

bool BuildDepthOfFieldConstants(const float viewProjection[16], const float focus[3], int width, int height,
    unsigned int phase, bool rotate, DepthOfFieldShaderConstants *constants)
{
    if(!constants || width <= 0 || height <= 0)
        return false;
    *constants = {};
    float depth[3];
    ViewDepthParameters(viewProjection, depth);
    const float *m = viewProjection;
    const float focusDepth = m[3] * focus[0] + m[7] * focus[1] + m[11] * focus[2] + m[15];
    if(depth[2] < 0.5f || !(focusDepth > 1.0f))
        return false;
    constants->targetSize[0] = static_cast<float>(width);
    constants->targetSize[1] = static_cast<float>(height);
    constants->targetSize[2] = 1.0f / static_cast<float>(width);
    constants->targetSize[3] = 1.0f / static_cast<float>(height);
    std::copy_n(depth, 3, constants->depthParameters);
    constants->depthParameters[3] = focusDepth;
    constants->cocParameters[0] = kDepthOfFieldFarRadius * static_cast<float>(height);
    constants->cocParameters[1] = kDepthOfFieldNearRadius * static_cast<float>(height);
    constants->cocParameters[2] = kDepthOfFieldNearStart;
    constants->cocParameters[3] = std::max(focusDepth * kDepthOfFieldFarStart, kDepthOfFieldFarMinimum);
    constants->passParameters[0] = static_cast<float>(DepthOfFieldTileSize(height));
    // Eight rotations over the jitter cycle, which the temporal resolve
    // integrates into one denser spiral.
    constants->passParameters[1] = rotate ?
        static_cast<float>(phase % kTemporalJitterPhases) * (6.28318531f / kTemporalJitterPhases) : 0.0f;
    constants->bokehParameters[0] = static_cast<float>(kDepthOfFieldBlades);
    constants->bokehParameters[1] = kDepthOfFieldRoundness;
    constants->bokehParameters[2] = kDepthOfFieldCatsEye;
    constants->bokehParameters[3] = kDepthOfFieldBladeRotation;
    return true;
}
} // namespace Priston::Render
