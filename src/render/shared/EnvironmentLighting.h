#pragma once

#include "render/scene/RenderMesh.h"

namespace Priston::Render
{
inline void PopulateEnvironmentLighting(const EnvironmentLightingFrame& frame,
    StageShaderConstants& constants, bool receive = true)
{
    for(unsigned int i = 0; i < 3; ++i)
    {
        constants.environmentAmbient[i] = frame.ambient[i];
        constants.environmentSunlight[i] = frame.sunlight[i];
        constants.environmentToSun[i] = frame.toSun[i];
    }
    constants.environmentAmbient[3] = frame.enabled && receive ? 1.0f : 0.0f;
    constants.environmentSunlight[3] = frame.groundAlbedo;
    // World surfaces take authored light, with or without an outdoor environment.
    constants.environmentToSun[3] = receive ? 1.0f : 0.0f;
    const bool outdoor = frame.enabled && receive;
    constants.photometricLight[0] = outdoor ? frame.lampRadiance : 0.0f;
    constants.photometricLight[1] = outdoor ? frame.effectRadiance : 0.0f;
    constants.photometricLight[2] = constants.photometricLight[3] = 0.0f;
    for(unsigned int i = 0; i < 3; ++i)
        constants.environmentColorBase[i] = outdoor ? frame.colorBase[i] : 0.0f;
    constants.environmentColorBase[3] = 0.0f;
}
}
