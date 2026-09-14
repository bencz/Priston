#pragma once

#include "smLib3d/smd3d.h"

namespace Priston
{
namespace Render
{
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
}
}
