#pragma once

#include "render/scene/ProjectedPrimitive.h"
#include <algorithm>

namespace Priston::Render
{
// Native shader parameters shared by projected backends; no arbitrary source
// selectors or independent RGB/alpha combiners. Alpha multiplies layer alpha.
struct ProjectedMaterialConstants
{
    float outlineColor[4];
    float layers[kMaxMaterialTextureStages][4]; // operation, hasTexture, enabled, reserved
    float alphaRef;
    float outline;
    // One when the target is the linear HDR scene.
    float outputLinear;
    float padding;
};
static_assert(sizeof(ProjectedMaterialConstants) == 160);

// projected_interface.glsl ProjectedConstants: the pixel-to-clip transform
// (Direct3D [0, 1] depth) followed by the material.
struct ProjectedShaderConstants
{
    float ortho[16];
    ProjectedMaterialConstants material;
};
static_assert(sizeof(ProjectedShaderConstants) == 224);

inline ProjectedMaterialConstants BuildProjectedMaterialConstants(
    const ProjectedPrimitiveState& state, const bool (&textures)[kMaxMaterialTextureStages], float alphaRef)
{
    ProjectedMaterialConstants result{};
    std::copy_n(state.outlineColor, 4, result.outlineColor);
    result.outline = state.outline ? 1.0f : 0.0f;
    result.alphaRef = std::clamp(alphaRef, 0.0f, 1.0f);
    for(unsigned i = 0; i < kMaxMaterialTextureStages; ++i)
    {
        result.layers[i][0] = static_cast<float>(state.textureStages[i].colorOperation);
        result.layers[i][1] = textures[i] ? 1.0f : 0.0f;
        result.layers[i][2] = state.textureStages[i].enabled ? 1.0f : 0.0f;
    }
    return result;
}
}
