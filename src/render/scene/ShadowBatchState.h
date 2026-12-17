#pragma once

#include <algorithm>
#include <cmath>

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
	// The receivers the camera sees, for a sun cascade: the camera's six planes (inside positive, normalized and moved
	// out by the cascade's filter reach) and the direction toward the sun. A caster is needed only if its box, swept
	// away from the sun, reaches that volume: a box outside a plane the sweep does not cross shades nothing visible.
	struct SunReceiverView
	{
		float planes[6][4] = {};
		float toLight[3] = {};

		// matrix: the camera's world-to-clip matrix (row vectors, clip depth 0..1).
		void Build(const float *matrix, const float lightDirection[3], float reach)
		{
			for(int index = 0; index < 6; ++index)
			{
				const int axis = index / 2;
				const float sign = (index & 1) ? -1.0f : 1.0f;
				const bool nearZero = index == 4;
				float *plane = planes[index];
				for(int component = 0; component < 3; ++component)
					plane[component] = nearZero ? matrix[component * 4 + 2]
						: matrix[component * 4 + 3] + sign * matrix[component * 4 + axis];
				plane[3] = nearZero ? matrix[14] : matrix[15] + sign * matrix[12 + axis];
				const float length = std::sqrt(plane[0] * plane[0] + plane[1] * plane[1] + plane[2] * plane[2]);
				for(int component = 0; component < 4; ++component)
					plane[component] = length > 0.0f ? plane[component] / length : 0.0f;
				if(length > 0.0f)
					plane[3] += reach;
			}
			std::copy_n(lightDirection, 3, toLight);
		}

		bool Excludes(const float minimum[3], const float maximum[3]) const
		{
			for(const auto &plane : planes)
			{
				// Swept away from the sun, the box moves toward the plane's inside when the sweep faces it.
				if(-(plane[0] * toLight[0] + plane[1] * toLight[1] + plane[2] * toLight[2]) > 0.0f)
					continue;
				float distance = plane[3];
				for(int component = 0; component < 3; ++component)
					distance += plane[component] * (plane[component] >= 0.0f ? maximum[component] : minimum[component]);
				if(distance < 0.0f)
					return true;
			}
			return false;
		}
	};

	struct ShadowCascadeReplay
	{
		const float *innerMatrix = nullptr;
		float limit = 0.0f;
		// Casters whose shadows no visible receiver takes; null draws them all.
		const SunReceiverView *receivers = nullptr;
		bool viewLod = false;
		bool cameraView = false;
		// Ray scene capture: ranges also split on their base image and its UV
		// offset, and a Draw that takes a seventh argument receives that image.
		bool colorTextures = false;

		bool Excludes(const float minimum[3], const float maximum[3]) const
		{
			for(unsigned int axis = 0; axis < 3; ++axis)
				if(!(minimum[axis] <= maximum[axis]))
					return false;
			if(receivers && receivers->Excludes(minimum, maximum))
				return true;
			if(!innerMatrix || !(limit > 0.0f))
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
