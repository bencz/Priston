#pragma once

#include "render/scene/RenderMesh.h"

namespace Priston::Render
{
// Normalized-depth allowance for rounding, separate from the receiver-plane
// slope correction in the shaders. 0.00022 displaced the near receiver by
// 0.792 world units and erased shadows between nearby opaque surfaces.
inline constexpr float kShadowReceiverDepthBias = 0.00001f;

inline bool IsShadowMask(BlendMode blend)
{
    return blend == BlendMode::Shadow || blend == BlendMode::InverseShadow;
}

// A legacy color-pass depth write is not sufficient evidence that a primitive
// is a physical occluder: authored shadow masks also write camera depth.
inline bool BatchCastsShadow(const MeshBatch& batch)
{
    return BatchWritesDepth(batch) && !IsShadowMask(batch.descriptor.blendMode);
}

inline bool BatchSelfIlluminated(const MeshBatch& batch)
{
    return batch.legacyMaterial && batch.legacyMaterial->SelfIllum != 0;
}

// Multiplicative shadow overlays are masks, not illuminated surfaces. Their
// destination already contains light visibility. Applying it to the
// source again squares the shadow (or distorts inverse-shadow masks).
// A self-illuminated mask (the actor blob shadow) ignores the global tint, as
// classic's unlit vertex colors did, and fogs toward its neutral value, so its
// texture border never darkens the ground.
inline void ConfigureShadowReceiver(BlendMode blend, const StageShaderConstants& source,
    StageShaderConstants& destination, bool selfIlluminated = false)
{
    for(unsigned int i = 0; i < 4; ++i)
    {
        destination.shadowParameters[i] = source.shadowParameters[i];
        destination.pointShadowParameters[i] = source.pointShadowParameters[i];
        destination.environmentAmbient[i] = source.environmentAmbient[i];
        destination.colorAdjustment[i] = source.colorAdjustment[i];
        destination.fogColor[i] = source.fogColor[i];
    }
    if(selfIlluminated && IsShadowMask(blend))
        for(unsigned int i = 0; i < 3; ++i)
        {
            destination.colorAdjustment[i] = 0.0f;
            destination.fogColor[i] = blend == BlendMode::Shadow ? 1.0f : 0.0f;
        }
    // Glow/additive overlays and authored shadow masks are not base-lit
    // surfaces. Restore the flag on each batch: draw constants are reused.
    destination.environmentToSun[3] = source.environmentToSun[3];
    if(IsShadowMask(blend) || blend == BlendMode::Additive || blend == BlendMode::AdditiveColor)
        destination.environmentAmbient[3] = destination.environmentToSun[3] = 0.0f;
    if(IsShadowMask(blend))
    {
        destination.shadowParameters[3] = 0.0f;
        destination.pointShadowParameters[0] = 0.0f;
    }
}
}
