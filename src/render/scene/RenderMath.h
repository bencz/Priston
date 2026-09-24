#pragma once

#include "core/GameUnits.h"
#include "platform/Types.h"
#include <smLib3d/Math.h>
#include <cstdint>

// Shared projection input for scene and projected effects. World positions
// remain game Q8; viewport extents and the movable center are in pixels.
struct smRGB
{
	DWORD r, g, b;
};

#define DEFAULT_CONTRAST			300
#define DEFAULT_BRIGHT				160
extern int DispPolyCnt;
extern int MidX, MidY;
extern int smViewportWidth, smViewportHeight;
extern int viewdistZ;
extern int AddDepthZ;
extern int ViewPointLen, ccDistZMin;
extern smRGB ccBackColor;
extern DWORD smBackColor;
void smSetViewportSize(int width, int height);
void smInitColorZClip(int r, int g, int b);
float smConvZ3D(float z);

namespace Priston
{
namespace Render
{
	// Authored model light: Y-up Q8 vector, before presentation-only scale.
	// Endpoint vectors deform with the mesh; ordinary vectors follow its root.
	// Output is logical RGBA, including signed light overflow above 255.
	void EvaluatePristonVertexLight(std::int64_t x, std::int64_t y, std::int64_t z,
		bool endpoint, const POINT3D &light, short output[4]);

	// Game fixed-point position and draw angles -> native Y-up model root.
	// Retains GameMath's Q8 rotation rounding; requires startup initSinCos().
	// Actor facing correction belongs to the caller; equipment/items use draw angles.
	smLib3d::Matrix BuildModelTransform(const POINT3D &position, const POINT3D &angle, double scale = 1);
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
