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
}
}
