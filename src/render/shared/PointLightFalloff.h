#pragma once

#include "render/scene/RenderMesh.h"

#include <algorithm>
#include <cmath>

namespace Priston::Render
{
// Attenuation of a point light at squared distance distanceSquared (world
// units). Classic lamps: 1 - d^2/r^2. Photometric lamps carry color in byte
// light times squared world units: the inverse square of distance, never
// closer than the emitting sphere (or one unit), windowed to the range by
// (1 - (d/r)^4)^2 (Karis 2013). Mirrors PointLightAttenuation in
// stage_constants.glsl.
inline float PointLightAttenuation(float distanceSquared, float rangeSquared, bool photometric, float sourceRadius)
{
	if(!photometric)
		return std::max(1.0f - distanceSquared / rangeSquared, 0.0f);
	const float ratio = distanceSquared / rangeSquared;
	const float window = std::clamp(1.0f - ratio * ratio, 0.0f, 1.0f);
	return window * window / std::max(distanceSquared, std::max(sourceRadius * sourceRadius, 1.0f));
}

// Largest color channel the light delivers at distanceSquared.
inline float PointLightStrength(const RenderPointLight &light, float distanceSquared)
{
	const float range = light.positionRange[3];
	const float peak = std::max({std::fabs(light.color[0]), std::fabs(light.color[1]), std::fabs(light.color[2])});
	return peak * PointLightAttenuation(distanceSquared, range * range, light.photometric, light.sourceRadius);
}

// Strength at a quarter of the range: compares classic and photometric lamps
// where no receiver distance is known.
inline float PointLightReferenceStrength(const RenderPointLight &light)
{
	const float quarter = 0.25f * light.positionRange[3];
	return PointLightStrength(light, quarter * quarter);
}
} // namespace Priston::Render
