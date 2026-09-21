#pragma once

#include <cstring>

namespace Priston::Render
{
// Vertex lighting is an explicit lower-cost compatibility option. Pixel lighting
// only runs for batches with selected local lights; unlit batches keep the
// original vertex color/overflow interpolation, including its clamp order.
inline float ParsePointLightingQuality(const char* value)
{
    return value && std::strcmp(value, "vertex") == 0 ? 0.0f : 1.0f;
}
}
