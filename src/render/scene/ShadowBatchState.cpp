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
		return state;
	}
}
}
