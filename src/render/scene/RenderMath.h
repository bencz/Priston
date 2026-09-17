#pragma once

#include "smLib3d/smd3d.h"

namespace Priston
{
namespace Render
{
	// Shared depth range for the GPU scene and legacy projected effects.
	constexpr float kSceneFarPlane = 16384.0f;

	void BuildWorldViewProjection(
		float *outMatrix16,
		const POINT3D &camera,
		const POINT3D &target,
		int width,
		int height,
		float fovRadians,
		float nearPlane,
		float farPlane);

	// Builds the same view transform used by smRENDER3D when a camera animation
	// supplies its rotation matrix directly. The matrix is already a world-to-view
	// rotation; matrixScale is wfONE for smEMATRIX and 1<<FLOATS_EM for the shifted
	// smRENDER3D::mCamera representation.
	void BuildWorldViewProjectionFromLegacyCamera(
		float *outMatrix16,
		const POINT3D &camera,
		const smMATRIX &rotation,
		float matrixScale,
		int width,
		int height,
		float fovRadians,
		float nearPlane,
		float farPlane);

	// One state per cascade. Accumulate only focus translation in the current
	// light basis; rotating sunlight must not cross translation snap thresholds.
	struct DirectionalShadowSnapState
	{
		POINT3D previousFocus{};
		double residualTexels[2]{};
		double worldPerTexel = 0.0;
		bool initialized = false;
	};

	// Builds an orthographic view of a world-space region. Focus uses the game's
	// fixed-point coordinates; radius/depthExtent use renderer world units. Pass
	// persistent state and a positive resolution to stabilize focus translation.
	void BuildDirectionalLightViewProjection(
		float *outMatrix16,
		const float lightDirection[3],
		const POINT3D &focus,
		float radius,
		float depthExtent,
		int snapResolution = 0,
		DirectionalShadowSnapState *snapState = nullptr);
}
}
