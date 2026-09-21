#pragma once

#include "render/scene/WorldBatchState.h"
#include <algorithm>

namespace Priston::Render
{
// Prepare native texture handles and the shared shader state without issuing
// GPU commands. A base chain stops at its first missing stage; opacity layers
// enable only their selected stage and always use modulation.
template<class Handle>
bool ConfigureTextureStages(const WorldBatchState& batch, const BatchTextureSet<Handle>* textures,
    StageShaderConstants* constants, Handle* handles, int opacityStage = -1)
{
    if(!textures || !constants || !handles) return false;
    bool enabled[kMaxMaterialTextureStages]{};
    if(opacityStage >= 0)
    {
        if(static_cast<unsigned int>(opacityStage) >= kMaxMaterialTextureStages ||
            !batch.texturePresent[opacityStage] || !textures->stages[opacityStage]) return false;
        enabled[opacityStage] = true;
    }
    else
    {
        if(!batch.baseTextureCount || !batch.texturePresent[0] || !textures->stages[0]) return false;
        const auto count = std::min(batch.baseTextureCount, kMaxMaterialTextureStages);
        for(unsigned int stage = 0; stage < count; ++stage)
        {
            if(!batch.texturePresent[stage] || !textures->stages[stage]) break;
            enabled[stage] = true;
        }
    }
    for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
    {
        handles[stage] = enabled[stage] ? textures->stages[stage] : Handle{};
        auto* state = constants->textureStages[stage];
        state[0] = enabled[stage] ? batch.uvOffset[stage][0] : 0.0f;
        state[1] = enabled[stage] ? batch.uvOffset[stage][1] : 0.0f;
        state[2] = enabled[stage] ? 1.0f : 0.0f;
        const auto operation = opacityStage >= 0 ? TextureOperation::Modulate
            : batch.geometry.descriptor.textureOperation[stage];
        state[3] = enabled[stage] ? static_cast<float>(operation) : 0.0f;
    }
    return true;
}
}
