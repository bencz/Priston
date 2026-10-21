#include "render/scene/ShadowBatchState.h"
#include <algorithm>
#include <cmath>

namespace Priston
{
namespace Render
{
    void ShadowBatchGroup::Include(const MeshBatch& batch)
    {
        if(!hasBounds || !batch.indexCount) return;
        if(!batch.hasBounds)
        {
            hasBounds = false;
            return;
        }
        for(unsigned axis = 0; axis < 3; ++axis)
        {
            if(!std::isfinite(batch.boundsMin[axis]) || !std::isfinite(batch.boundsMax[axis]) ||
                batch.boundsMin[axis] > batch.boundsMax[axis])
            {
                hasBounds = false;
                return;
            }
            minimum[axis] = std::min(minimum[axis], batch.boundsMin[axis]);
            maximum[axis] = std::max(maximum[axis], batch.boundsMax[axis]);
        }
    }

	ShadowBatchState CaptureShadowBatchState(const MeshBatch &batch, DWORD renderTime)
	{
		ShadowBatchState state = {};
		state.geometry = batch;
		state.geometry.legacyMaterial = nullptr;

		const Priston::Render::TextureReference *baseTexture = ResolveBatchTexture(batch, renderTime, 0);
		state.hasBaseTexture = baseTexture != nullptr || ResolveAssetBatchTexture(batch, renderTime, 0) != nullptr;
		if(!state.hasBaseTexture && !batch.asset)
			return state;

		state.alphaTest = BatchUsesAlphaTest(batch, baseTexture, renderTime);
		if(state.alphaTest)
		{
			const int opacityStage = BatchSecondaryOpacityStage(batch);
			state.alphaStage = opacityStage >= 0
				? static_cast<unsigned int>(opacityStage) : 0u;
		}
		if(state.alphaTest)
		{
			BatchTextureOffset(batch, state.alphaStage, renderTime,
				&state.uvOffset[0], &state.uvOffset[1]);
		}
		const bool nativeMask = batch.asset && batch.descriptor.shadingModel != ShadingModel::Priston &&
			batch.descriptor.alphaMode == static_cast<unsigned>(smLib3d::AlphaMode::Mask);
		state.timeVariant = (state.alphaTest && BatchAlphaVariesWithTime(batch, state.alphaStage)) ||
			(nativeMask && batch.descriptor.animatedTexture) || batch.descriptor.displacement != 0;
		return state;
	}
}
}
