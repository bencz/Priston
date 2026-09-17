#pragma once

#include "render/scene/RenderMesh.h"

namespace Priston::Render
{
inline bool IsShadowMask(BlendMode blend)
{
    return blend == BlendMode::Shadow || blend == BlendMode::InverseShadow;
}

// A legacy color-pass depth write is not sufficient evidence that a primitive
// is a physical occluder: authored shadow masks also write camera depth.
inline bool BatchCastsDirectionalShadow(const MeshBatch& batch)
{
    return BatchWritesDepth(batch) && !IsShadowMask(batch.descriptor.blendMode);
}

// Multiplicative shadow overlays are masks, not illuminated surfaces. Their
// destination already contains directional visibility. Applying it to the
// source again squares the shadow (or distorts inverse-shadow masks).
inline void ConfigureShadowReceiver(BlendMode blend, const StageShaderConstants& source,
    StageShaderConstants& destination)
{
    for(unsigned int i = 0; i < 4; ++i)
        destination.shadowParameters[i] = source.shadowParameters[i];
    if(IsShadowMask(blend))
        destination.shadowParameters[3] = 0.0f;
}
}
