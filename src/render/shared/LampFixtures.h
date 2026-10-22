#pragma once

#include <array>
#include <cmath>
#include <vector>

#include "render/scene/RenderMesh.h"

namespace Priston::Render
{
// A lamp's own fixture (lantern, arm, post) is modelled as small pieces of
// the stage mesh next to its light. They cast no shadow from that light: a
// piece whose bounding sphere comes within kLampFixtureReach of a lamp is left
// out of the lamp's static shadow map. Larger pieces (ground, walls,
// buildings) always cast.
inline constexpr float kLampFixtureMaximumRadius = 64.0f;
inline constexpr float kLampFixtureReach = 24.0f;

// Per vertex, the bounding sphere (xyz centre, w radius) of the connected piece
// it belongs to (triangles sharing positions within 0.01 units) when the
// piece's radius is at most kLampFixtureMaximumRadius; zero otherwise.
std::vector<std::array<float, 4>> LampFixtureSpheres(const std::vector<WorldVertex> &vertices,
    const std::vector<unsigned int> &indices);

// The same rule for a caster's bounds (props and actors): a small caster whose
// bounding sphere comes within reach of the lamp is part of its fixture.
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
