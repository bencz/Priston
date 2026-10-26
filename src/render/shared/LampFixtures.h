#pragma once

#include <cmath>

#include "render/scene/RenderMesh.h"

namespace Priston::Render
{
// A lamp's own fixture (a lantern carried or mounted on a prop) casts no
// shadow from that light: a small caster (props and actors, by their bounds)
// whose bounding sphere comes within kLampFixtureReach of the lamp is part of
// its fixture. Larger casters always cast.
inline constexpr float kLampFixtureMaximumRadius = 64.0f;
inline constexpr float kLampFixtureReach = 24.0f;

inline bool IsLampFixture(const float light[3], const float minimum[3], const float maximum[3])
{
    float radius2 = 0.0f, distance2 = 0.0f;
    for(unsigned int axis = 0; axis < 3; ++axis)
    {
        const float half = 0.5f * (maximum[axis] - minimum[axis]);
        const float offset = 0.5f * (maximum[axis] + minimum[axis]) - light[axis];
        radius2 += half * half;
        distance2 += offset * offset;
    }
    const float radius = std::sqrt(radius2);
    return radius <= kLampFixtureMaximumRadius && std::sqrt(distance2) < radius + kLampFixtureReach;
}
} // namespace Priston::Render
