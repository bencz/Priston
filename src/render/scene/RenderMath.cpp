#include "render/scene/RenderMath.h"

#include <math.h>
#include <string.h>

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
		const POINT3D *snapOrigin)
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

		if(snapResolution > 0)
		{
			const float worldPerTexel = (2.0f * radius) / static_cast<float>(snapResolution);
			if(worldPerTexel > 0.0f)
			{
				Vec3 localCenter = center;
				if(snapOrigin)
				{
					localCenter.x -= FixedToWorld(snapOrigin->x);
					localCenter.y -= FixedToWorld(snapOrigin->y);
					localCenter.z -= FixedToWorld(snapOrigin->z);
				}
				const float centerX = Dot(localCenter, xAxis);
				const float centerY = Dot(localCenter, yAxis);
				const float snappedX = floorf(centerX / worldPerTexel + 0.5f) * worldPerTexel;
				const float snappedY = floorf(centerY / worldPerTexel + 0.5f) * worldPerTexel;
				const float offsetX = snappedX - centerX;
				const float offsetY = snappedY - centerY;
				center.x += xAxis.x * offsetX + yAxis.x * offsetY;
				center.y += xAxis.y * offsetX + yAxis.y * offsetY;
				center.z += xAxis.z * offsetX + yAxis.z * offsetY;
			}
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
