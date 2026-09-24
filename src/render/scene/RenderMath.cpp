#include "render/scene/RenderMath.h"
#include "core/GameMath.h"
#include "core/AngleTables.h"

#include <math.h>
#include <string.h>

int DispPolyCnt;

int MidX = 640 / 2;
int MidY = 480 / 2;
int smViewportWidth = 640;
int smViewportHeight = 480;
void smSetViewportSize(int width, int height)
{
    if (width > 0 && height > 0)
    {
        smViewportWidth = width;
        smViewportHeight = height;
    }
}
int	viewdistZ = 640 / 2;
int	AddDepthZ = 0;


int ViewPointLen = 38 * SizeMAPCELL;
int ccDistZMin = ViewPointLen - (20 * SizeMAPCELL);

namespace
{
	DWORD MakeRgba(int r, int g, int b, int a)
	{
		return (((DWORD)a & 0xFF) << 24) |
			(((DWORD)r & 0xFF) << 16) |
			(((DWORD)g & 0xFF) << 8) |
			((DWORD)b & 0xFF);
	}
}

smRGB ccBackColor;
DWORD smBackColor = MakeRgba(21, 17, 14, 255);

void smInitColorZClip(int r, int g, int b)
{
	ccBackColor.r = r;
	ccBackColor.g = g;
	ccBackColor.b = b;

	smBackColor = MakeRgba(r, g, b, 255);
}

float smConvZ3D(float z)
{
	float rz;

	rz = (z + (float)AddDepthZ) / 4096.f;

	if(rz < 0) rz = 0;
	if(rz > 1) rz = 1;

	return rz;
}


void Priston::Render::EvaluatePristonVertexLight(std::int64_t x, std::int64_t y, std::int64_t z,
	bool endpoint, const POINT3D &light, short output[4])
{
	const std::int64_t dot =
		x * static_cast<std::int64_t>(light.x) +
		y * static_cast<std::int64_t>(light.y) +
		z * static_cast<std::int64_t>(light.z);
	std::int64_t shade = dot >> FLOATNS;
	int red;
	int green;
	int blue;
	if(endpoint)
	{
		if(shade < 0)
			shade = -shade;
		shade /= 140;
		red = DEFAULT_BRIGHT - 50 + static_cast<int>(shade);
		green = DEFAULT_BRIGHT - 50 + static_cast<int>(static_cast<float>(shade) * 0.93f);
		blue = DEFAULT_BRIGHT - 50 + static_cast<int>(static_cast<float>(shade) * 0.84f);
	}
	else
	{
		shade /= DEFAULT_CONTRAST + 64;
		shade += DEFAULT_BRIGHT + 48;
		red = green = blue = static_cast<int>(shade);
	}

	output[0] = static_cast<short>(red);
	output[1] = static_cast<short>(green);
	output[2] = static_cast<short>(blue);
	output[3] = 255;
}

smLib3d::Matrix Priston::Render::BuildModelTransform(const POINT3D &position, const POINT3D &angle, double scale)
{
    smMATRIX rotation;
    smIdentityMatrix(rotation);
    if (angle.x || angle.y || angle.z)
    {
        smMATRIX pitch, yaw, roll;
        smIdentityMatrix(pitch);
        smIdentityMatrix(yaw);
        smIdentityMatrix(roll);
        smRotateXMatrix(pitch, angle.x & ANGLE_MASK);
        smRotateZMatrix(yaw, angle.y & ANGLE_MASK);
        smRotateYMatrix(roll, angle.z & ANGLE_MASK);
        smMatrixMult(rotation, roll, pitch);
        smMatrixMult(rotation, rotation, yaw);
    }
    // Keep the game's Q8 coefficients and multiply rounding. Imported model
    // coordinates are already Y-up, so swap both axes and transpose here.
    const double rows[3][3] = {
        {double(rotation._11), double(rotation._31), double(rotation._21)},
        {double(rotation._13), double(rotation._33), double(rotation._23)},
        {double(rotation._12), double(rotation._32), double(rotation._22)}};
    smLib3d::Matrix root;
    for (unsigned row = 0; row < 3; ++row)
        for (unsigned column = 0; column < 3; ++column)
            root(row, column) = rows[row][column] * (scale / fONE);
    root(0, 3) = double(position.x) / fONE;
    root(1, 3) = double(position.y) / fONE;
    root(2, 3) = double(position.z) / fONE;
    return root;
}

namespace
{
	struct Vec3
	{
		float x;
		float y;
		float z;
	};

	float FixedToWorld(int value)
	{
		return (float)value / (float)fONE;
	}

	Vec3 Subtract(const Vec3 &a, const Vec3 &b)
	{
		Vec3 value = { a.x - b.x, a.y - b.y, a.z - b.z };
		return value;
	}

	float Dot(const Vec3 &a, const Vec3 &b)
	{
		return (a.x * b.x) + (a.y * b.y) + (a.z * b.z);
	}

	Vec3 Cross(const Vec3 &a, const Vec3 &b)
	{
		Vec3 value = {
			(a.y * b.z) - (a.z * b.y),
			(a.z * b.x) - (a.x * b.z),
			(a.x * b.y) - (a.y * b.x)
		};
		return value;
	}

	Vec3 Normalize(const Vec3 &value)
	{
		float length = sqrtf(Dot(value, value));
		if(length <= 0.0001f)
		{
			Vec3 fallback = { 0.0f, 0.0f, 1.0f };
			return fallback;
		}

		Vec3 normalized = { value.x / length, value.y / length, value.z / length };
		return normalized;
	}

	void MultiplyRowMajor(float *out, const float *a, const float *b)
	{
		float result[16];
		for(int row = 0; row < 4; ++row)
		{
			for(int col = 0; col < 4; ++col)
			{
				result[(row * 4) + col] =
					(a[(row * 4) + 0] * b[(0 * 4) + col]) +
					(a[(row * 4) + 1] * b[(1 * 4) + col]) +
					(a[(row * 4) + 2] * b[(2 * 4) + col]) +
					(a[(row * 4) + 3] * b[(3 * 4) + col]);
			}
		}
		memcpy(out, result, sizeof(result));
	}
}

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
		float farPlane)
	{
		if(!outMatrix16)
			return;

		float aspect = height > 0 ? (float)width / (float)height : 1.0f;
		if(aspect <= 0.0001f)
			aspect = 1.0f;

		Vec3 eye = { FixedToWorld(camera.x), FixedToWorld(camera.y), FixedToWorld(camera.z) };
		Vec3 focus = { FixedToWorld(target.x), FixedToWorld(target.y), FixedToWorld(target.z) };
		Vec3 up = { 0.0f, 1.0f, 0.0f };

		Vec3 zAxis = Normalize(Subtract(focus, eye));
		Vec3 xAxis = Normalize(Cross(up, zAxis));
		Vec3 yAxis = Cross(zAxis, xAxis);

		float view[16] = {
			xAxis.x, yAxis.x, zAxis.x, 0.0f,
			xAxis.y, yAxis.y, zAxis.y, 0.0f,
			xAxis.z, yAxis.z, zAxis.z, 0.0f,
			-Dot(xAxis, eye), -Dot(yAxis, eye), -Dot(zAxis, eye), 1.0f
		};

		float yScale = 1.0f / tanf(fovRadians * 0.5f);
		float xScale = yScale / aspect;
		float zScale = farPlane / (farPlane - nearPlane);
		float projection[16] = {
			xScale, 0.0f, 0.0f, 0.0f,
			0.0f, yScale, 0.0f, 0.0f,
			0.0f, 0.0f, zScale, 1.0f,
			0.0f, 0.0f, -nearPlane * zScale, 0.0f
		};

		MultiplyRowMajor(outMatrix16, view, projection);
	}

	void BuildWorldViewProjectionFromLegacyCamera(
		float *outMatrix16,
		const POINT3D &camera,
		const smMATRIX &rotation,
		float matrixScale,
		int width,
		int height,
		float fovRadians,
		float nearPlane,
		float farPlane)
	{
		if(!outMatrix16 || matrixScale == 0.0f)
			return;

		float aspect = height > 0 ? (float)width / (float)height : 1.0f;
		if(aspect <= 0.0001f)
			aspect = 1.0f;

		const float inverseScale = 1.0f / matrixScale;
		const Vec3 eye = {FixedToWorld(camera.x), FixedToWorld(camera.y), FixedToWorld(camera.z)};
		const Vec3 right = {
			rotation._11 * inverseScale,
			rotation._21 * inverseScale,
			rotation._31 * inverseScale};
		const Vec3 up = {
			rotation._12 * inverseScale,
			rotation._22 * inverseScale,
			rotation._32 * inverseScale};
		const Vec3 forward = {
			rotation._13 * inverseScale,
			rotation._23 * inverseScale,
			rotation._33 * inverseScale};

		// smRENDER3D transforms a world delta by dotting it with these three
		// columns. Keeping those columns intact also preserves animated camera roll.
		const float view[16] = {
			right.x, up.x, forward.x, 0.0f,
			right.y, up.y, forward.y, 0.0f,
			right.z, up.z, forward.z, 0.0f,
			-Dot(right, eye), -Dot(up, eye), -Dot(forward, eye), 1.0f};

		const float yScale = 1.0f / tanf(fovRadians * 0.5f);
		const float xScale = yScale / aspect;
		const float zScale = farPlane / (farPlane - nearPlane);
		const float projection[16] = {
			xScale, 0.0f, 0.0f, 0.0f,
			0.0f, yScale, 0.0f, 0.0f,
			0.0f, 0.0f, zScale, 1.0f,
			0.0f, 0.0f, -nearPlane * zScale, 0.0f};

		MultiplyRowMajor(outMatrix16, view, projection);
	}

	void BuildDirectionalLightViewProjection(
		float *outMatrix16,
		const float lightDirection[3],
		const POINT3D &focus,
		float radius,
		float depthExtent,
		int snapResolution,
		DirectionalShadowSnapState *snapState)
	{
		if(!outMatrix16 || !lightDirection)
			return;

		radius = radius > 1.0f ? radius : 1.0f;
		depthExtent = depthExtent > 1.0f ? depthExtent : 1.0f;
		Vec3 center = {FixedToWorld(focus.x), FixedToWorld(focus.y), FixedToWorld(focus.z)};
		const Vec3 direction = Normalize(
			{lightDirection[0], lightDirection[1], lightDirection[2]});
		Vec3 up = {0.0f, 1.0f, 0.0f};
		const float verticalAlignment = Dot(direction, up);
		if(verticalAlignment > 0.95f || verticalAlignment < -0.95f)
			up = {0.0f, 0.0f, 1.0f};

		const Vec3 zAxis = {-direction.x, -direction.y, -direction.z};
		const Vec3 xAxis = Normalize(Cross(up, zAxis));
		const Vec3 yAxis = Cross(zAxis, xAxis);

		if(snapResolution > 0 && snapState)
		{
			const double worldPerTexel = (2.0 * radius) / snapResolution;
			if(!snapState->initialized || snapState->worldPerTexel != worldPerTexel)
			{
				*snapState = {};
				snapState->previousFocus = focus;
				snapState->worldPerTexel = worldPerTexel;
				snapState->initialized = true;
			}
			// A distant fixed origin rotated with the sun changed the rounded grid
			// coordinate even while focus stood still. Integrate focus displacement
			// instead; its fractional phase stays constant during solar rotation.
			// Subtract in double before converting fixed point (teleports can span
			// the full signed coordinate range). Bounded residuals avoid rebasing.
			const double dx = (double(focus.x) - snapState->previousFocus.x) / fONE;
			const double dy = (double(focus.y) - snapState->previousFocus.y) / fONE;
			const double dz = (double(focus.z) - snapState->previousFocus.z) / fONE;
			snapState->residualTexels[0] += (dx * xAxis.x + dy * xAxis.y + dz * xAxis.z) / worldPerTexel;
			snapState->residualTexels[1] += (dx * yAxis.x + dy * yAxis.y + dz * yAxis.z) / worldPerTexel;
			for(double &residual : snapState->residualTexels)
				residual -= floor(residual + 0.5);
			snapState->previousFocus = focus;
			const float offsetX = static_cast<float>(-snapState->residualTexels[0] * worldPerTexel);
			const float offsetY = static_cast<float>(-snapState->residualTexels[1] * worldPerTexel);
			center.x += xAxis.x * offsetX + yAxis.x * offsetY;
			center.y += xAxis.y * offsetX + yAxis.y * offsetY;
			center.z += xAxis.z * offsetX + yAxis.z * offsetY;
		}

		const Vec3 eye = {
			center.x + direction.x * depthExtent,
			center.y + direction.y * depthExtent,
			center.z + direction.z * depthExtent};
		const float view[16] = {
			xAxis.x, yAxis.x, zAxis.x, 0.0f,
			xAxis.y, yAxis.y, zAxis.y, 0.0f,
			xAxis.z, yAxis.z, zAxis.z, 0.0f,
			-Dot(xAxis, eye), -Dot(yAxis, eye), -Dot(zAxis, eye), 1.0f};

		const float inverseRadius = 1.0f / radius;
		const float inverseDepth = 1.0f / (depthExtent * 2.0f);
		const float projection[16] = {
			inverseRadius, 0.0f, 0.0f, 0.0f,
			0.0f, inverseRadius, 0.0f, 0.0f,
			0.0f, 0.0f, inverseDepth, 0.0f,
			0.0f, 0.0f, 0.0f, 1.0f};
		MultiplyRowMajor(outMatrix16, view, projection);
	}

}
}
