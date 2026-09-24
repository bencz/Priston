#pragma once

#include "render/scene/RenderMesh.h"
#include <limits>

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

    inline constexpr std::size_t kShadowBatchGroupSize = 16;
    // Compact broad phase over consecutive captured batches; never changes
    // index order or replaces the original per-batch clip/material policy.
    struct ShadowBatchGroup
    {
        float minimum[3] = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
            std::numeric_limits<float>::max()};
        float maximum[3] = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(),
            std::numeric_limits<float>::lowest()};
        bool hasBounds = true;
        void Include(const MeshBatch& batch);
    };
}
}
