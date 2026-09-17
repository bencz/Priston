#pragma once

#include "render/scene/RenderMesh.h"

namespace Priston
{
namespace Render
{
	// Material state resolved while the legacy material is live.  Shadow replay
	// must not follow MeshBatch::legacyMaterial, which belongs to mutable game
	// resources rather than to the frame command.
	struct ShadowBatchState
	{
		MeshBatch geometry;
		bool hasBaseTexture = false;
		bool alphaTest = false;
		unsigned int alphaStage = 0;
		float uvOffset[2] = {};
	};

	ShadowBatchState CaptureShadowBatchState(const MeshBatch &batch, DWORD renderTime);
}
}
