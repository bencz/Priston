#pragma once

#include "render/scene/WorldBatchState.h"
#include <algorithm>

namespace Priston::Render
{
// Resolved at capture, before the live material and equipment selection expire.
inline void ConfigureEquipmentOverlay(WorldBatchState& batch, const float offset[2], bool baseOpacity)
{
    batch.equipmentOverlay = true;
    batch.baseTextureCount = 2;
    batch.opacityStage = -1;
    batch.alphaTest = baseOpacity;
    for(unsigned stage = 0; stage < kMaxMaterialTextureStages; ++stage)
    {
        batch.texturePresent[stage] = stage < 2;
        if(stage != 0)
        {
            batch.uvOffset[stage][0] = stage == 1 ? offset[0] : 0.0f;
            batch.uvOffset[stage][1] = stage == 1 ? offset[1] : 0.0f;
        }
    }
    batch.geometry.descriptor.textureCount = 2;
    batch.geometry.descriptor.textureOperation[0] = TextureOperation::Modulate;
    batch.geometry.descriptor.textureOperation[1] = TextureOperation::Add;
    batch.geometry.descriptor.textureSampling[1] = {};
}

// Prepare native texture handles and the shared shader state without issuing
// GPU commands. A base chain stops at its first missing stage; opacity layers
// enable only their selected stage and always use modulation.
inline void ConfigureMaterialConstants(const MaterialDescriptor &material, StageShaderConstants *constants)
{
    std::copy_n(material.baseColor, 4, constants->materialBaseColor);
    std::copy_n(material.emissive, 3, constants->materialEmissiveRoughness);
    constants->materialEmissiveRoughness[3] = material.roughness;
    constants->materialParameters[0] = static_cast<float>(material.shadingModel);
    constants->materialParameters[1] = material.metallic;
    constants->materialParameters[2] = material.normalScale;
    constants->materialParameters[3] = material.occlusionStrength;
    constants->materialAlpha[0] = static_cast<float>(material.alphaMode);
    constants->materialAlpha[1] = material.alphaCutoff;
    constants->materialAlpha[2] = material.cullMode == CullMode::None ? 1.0f : 0.0f;
    constants->materialAlpha[3] = material.derivativeNormalFrame ? 1.0f : 0.0f;
    constants->materialChannels[0] = static_cast<float>(material.textureChannel[2]);
    constants->materialChannels[1] = static_cast<float>(material.textureChannel[3]);
    constants->materialChannels[2] = static_cast<float>(material.textureChannel[4]);
    constants->materialChannels[3] = 0.0f;
    constants->materialHeight[0] = material.heightScale;
    constants->materialHeight[1] = static_cast<float>(material.textureChannel[6]);
    constants->materialHeight[2] = static_cast<float>(material.parallaxStages);
    constants->materialCoat[0] = material.clearcoat;
    constants->materialCoat[1] = material.clearcoatRoughness;
    constants->materialCoat[2] = material.clearcoatNormalScale;
    constants->materialCoat[3] = material.sheenRoughness;
    std::copy_n(material.sheenColor, 3, constants->materialSheen);
    constants->materialSheen[3] = material.diffuseTransmission;
    std::copy_n(material.diffuseTransmissionColor, 3, constants->materialTransmission);
    std::copy_n(material.subsurface, 3, constants->materialSubsurface);
    unsigned int layerMask = 0;
    for(unsigned int map = 0; map < kMaterialLayerMaps; ++map)
    {
        const int stage = material.layerStages[map];
        constants->materialLayerStages[map / 4][map % 4] = stage < 0 ? -1.0f :
            static_cast<float>(stage + 8 * static_cast<int>(material.textureChannel[stage]));
        if(stage >= 0)
            layerMask |= 1u << stage;
    }
    constants->materialLayerStages[1][3] = static_cast<float>(layerMask);
}

// The physically based program without parallax, clearcoat, sheen, diffuse transmission and screen reflections
// (StagePbrCoreFragment) shades this draw as the whole one does: its material has none of them, and the screen
// reflections are off or end below its roughness, which no roughness map can lower. Baked materials take no
// reflections or layers.
inline bool PbrCoreShadingSuffices(const StageShaderConstants& constants)
{
    const auto coreStage = [&](unsigned int stage) {
        return constants.textureStages[stage][2] > 0.5f &&
            ((static_cast<unsigned int>(constants.materialLayerStages[1][3] + 0.5f) >> stage) & 1u) == 0;
    };
    if(constants.materialHeight[0] > 0.0f && coreStage(6))
        return false;
    if(constants.materialParameters[0] > 1.5f)
        return true;
    if(constants.materialCoat[0] > 0.0f || constants.materialSheen[3] > 0.0f ||
        std::max({constants.materialSheen[0], constants.materialSheen[1], constants.materialSheen[2]}) > 0.0f)
        return false;
    return constants.screenReflection[0] <= 0.0f ||
        (!coreStage(2) && std::clamp(constants.materialEmissiveRoughness[3], 0.045f, 1.0f) >= constants.screenReflection[3]);
}

template<class Handle>
bool ConfigureTextureStages(const WorldBatchState& batch, const BatchTextureSet<Handle>* textures,
    StageShaderConstants* constants, Handle* handles, int opacityStage = -1)
{
    if(!textures || !constants || !handles) return false;
    ConfigureMaterialConstants(batch.geometry.descriptor, constants);
    const bool outline = constants->actorOutlineOffset[3] > 0.5f;
    constants->actorMaterialParameters[0] =
        batch.equipmentOverlay && !batch.geometry.hasSecondaryUv && !outline ? 1.0f : 0.0f;
    constants->actorMaterialParameters[3] = batch.geometry.computedLight ? 1.0f : 0.0f;
    if(outline && opacityStage >= 0) return false;
    bool enabled[kMaxMaterialTextureStages]{};
    if(opacityStage >= 0)
    {
        if(static_cast<unsigned int>(opacityStage) >= kMaxMaterialTextureStages ||
            !batch.texturePresent[opacityStage] || !textures->stages[opacityStage]) return false;
        enabled[opacityStage] = true;
    }
    else
    {
        const bool priston = batch.geometry.descriptor.shadingModel == ShadingModel::Priston;
        if(priston &&
            (!batch.baseTextureCount || !batch.texturePresent[0] || !textures->stages[0])) return false;
        const auto count = outline ? 1u : std::min(batch.baseTextureCount, kMaxMaterialTextureStages);
        for(unsigned int stage = 0; stage < count; ++stage)
        {
            if(!batch.texturePresent[stage] || !textures->stages[stage])
            {
                if(!priston)
                {
                    if(batch.texturePresent[stage]) return false;
                    continue;
                }
                break;
            }
            enabled[stage] = true;
        }
    }
    for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
    {
        handles[stage] = enabled[stage] ? textures->stages[stage] : Handle{};
        auto* state = constants->textureStages[stage];
        state[0] = enabled[stage] && !outline ? batch.uvOffset[stage][0] : 0.0f;
        state[1] = enabled[stage] && !outline ? batch.uvOffset[stage][1] : 0.0f;
        state[2] = enabled[stage] ? 1.0f : 0.0f;
        const auto operation = opacityStage >= 0 ? TextureOperation::Modulate
            : batch.geometry.descriptor.textureOperation[stage];
        state[3] = enabled[stage] ? static_cast<float>(operation) : 0.0f;
    }
    return true;
}
}
