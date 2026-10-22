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
		// Cutout coverage follows the render clock (animated frames or UV
		// animation), so cached depth of this batch goes stale on its own.
		bool timeVariant = false;
		// Level range drawn by the main view; zero count means geometry's base range.
		unsigned int viewFirstIndex = 0;
		unsigned int viewIndexCount = 0;
	};

	enum class ShadowBatchFilter { All, Static, TimeVariant };

	// Directional cascades share one orthographic light orientation and receivers
	// select near/middle maps by light-space XY alone, so a caster only shadows
	// receivers on its own light rays. Bounds projecting strictly inside `limit`
	// of the inner cascade (its blend-free core less this cascade's filter reach)
	// reach no receiver that samples this cascade. Malformed bounds fail open.
	// viewLod casts each batch with the level range its main view drew, so no
	// visible receiver is shadowed by a caster coarser than itself. cameraView
	// replays casters through the frame camera (camera depth): ranges keep the
	// color pass's face culling.
	struct ShadowCascadeReplay
	{
		const float *innerMatrix = nullptr;
		float limit = 0.0f;
		bool viewLod = false;
		bool cameraView = false;
		// Ray scene capture: ranges also split on their base image and its UV
		// offset, and a Draw that takes a seventh argument receives that image.
		bool colorTextures = false;

		bool Excludes(const float minimum[3], const float maximum[3]) const
		{
			if(!innerMatrix || !(limit > 0.0f))
				return false;
			for(unsigned int axis = 0; axis < 3; ++axis)
				if(!(minimum[axis] <= maximum[axis]))
					return false;
			const float *m = innerMatrix;
			for(unsigned int corner = 0; corner < 8; ++corner)
			{
				const float p[3] = {corner & 1 ? maximum[0] : minimum[0], corner & 2 ? maximum[1] : minimum[1],
					corner & 4 ? maximum[2] : minimum[2]};
				const float x = p[0] * m[0] + p[1] * m[4] + p[2] * m[8] + m[12];
				const float y = p[0] * m[1] + p[1] * m[5] + p[2] * m[9] + m[13];
				if(!(x < limit && x > -limit && y < limit && y > -limit))
					return false;
			}
			return true;
		}
		bool Excludes(const MeshBatch &batch) const
		{
			return batch.hasBounds && Excludes(batch.boundsMin, batch.boundsMax);
		}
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
