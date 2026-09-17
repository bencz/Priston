#include "render/scene/ShadowBatchState.h"

namespace Priston
{
namespace Render
{
	ShadowBatchState CaptureShadowBatchState(const MeshBatch &batch, DWORD renderTime)
	{
		ShadowBatchState state = {};
		state.geometry = batch;
		state.geometry.legacyMaterial = nullptr;

		const smTEXTUREHANDLE *baseTexture = ResolveBatchTexture(batch, renderTime, 0);
		state.hasBaseTexture = baseTexture != nullptr;
		if(!baseTexture)
			return state;

		state.alphaTest = BatchUsesAlphaTest(batch, baseTexture);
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
		return state;
	}
}
}
