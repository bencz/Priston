#pragma once

#include <array>
#include <cmath>
#include <cstdint>

#include "render/scene/ProjectedPrimitive.h"

namespace Priston::Render
{
	struct DepthVisibilityRequest
	{
		float coverage = 1.0f;
		bool issue = false;
	};

	// Captured at the query's original scene position. The GPU probe is generated
	// only during replay; it writes neither scene color nor depth.
	struct DepthVisibilityProbe
	{
		std::uint64_t key = 0;
		float centerX = 0.0f;
		float centerY = 0.0f;
		float depth = 0.0f;
		int width = 0;
		int height = 0;
		float expectedSamples = 0.0f;

		bool Valid() const
		{
			return width > 0 && height > 0 && expectedSamples > 0.0f &&
				std::isfinite(centerX) && std::isfinite(centerY) &&
				std::isfinite(depth) && std::isfinite(expectedSamples);
		}

		std::array<ProjectedPrimitiveVertex, 6> Vertices() const
		{
			constexpr float radius = 4.0f;
			const float left = centerX - radius, right = centerX + radius;
			const float top = centerY - radius, bottom = centerY + radius;
			const float positions[6][2] = {
				{left, top}, {right, top}, {left, bottom},
				{right, top}, {right, bottom}, {left, bottom}};
			std::array<ProjectedPrimitiveVertex, 6> vertices{};
			for(unsigned int i = 0; i < vertices.size(); ++i)
			{
				vertices[i].position[0] = positions[i][0];
				vertices[i].position[1] = positions[i][1];
				vertices[i].position[2] = depth;
				vertices[i].diffuse = 0xffffffffu;
				vertices[i].rhw = 1.0f;
			}
			return vertices;
		}
	};
}
