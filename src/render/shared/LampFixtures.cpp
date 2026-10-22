#include "render/shared/LampFixtures.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <unordered_map>

namespace Priston::Render
{
std::vector<std::array<float, 4>> LampFixtureSpheres(const std::vector<WorldVertex> &vertices,
    const std::vector<unsigned int> &indices)
{
    std::vector<std::uint32_t> parent(vertices.size());
    for(std::uint32_t vertex = 0; vertex < parent.size(); ++vertex)
        parent[vertex] = vertex;
    const auto find = [&](std::uint32_t vertex) {
        while(parent[vertex] != vertex)
        {
            parent[vertex] = parent[parent[vertex]];
            vertex = parent[vertex];
        }
        return vertex;
    };
    const auto unite = [&](std::uint32_t a, std::uint32_t b) {
        a = find(a);
        b = find(b);
        if(a != b)
            parent[std::max(a, b)] = std::min(a, b);
    };
    std::unordered_map<std::uint64_t, std::uint32_t> welded;
    welded.reserve(vertices.size());
    for(std::uint32_t vertex = 0; vertex < vertices.size(); ++vertex)
    {
        std::uint64_t key = 14695981039346656037ull;
        for(const float value : {vertices[vertex].x, vertices[vertex].y, vertices[vertex].z})
            key = (key ^ static_cast<std::uint64_t>(std::llround(static_cast<double>(value) * 100.0))) *
                1099511628211ull;
        const auto found = welded.emplace(key, vertex);
        if(!found.second)
            unite(vertex, found.first->second);
    }
    for(std::size_t corner = 0; corner + 2 < indices.size(); corner += 3)
        if(indices[corner] < vertices.size() && indices[corner + 1] < vertices.size() &&
            indices[corner + 2] < vertices.size())
        {
            unite(indices[corner], indices[corner + 1]);
            unite(indices[corner], indices[corner + 2]);
        }

    struct Bounds
    {
        float minimum[3] = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
            std::numeric_limits<float>::max()};
        float maximum[3] = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(),
            std::numeric_limits<float>::lowest()};
    };
    std::unordered_map<std::uint32_t, Bounds> pieces;
    for(std::uint32_t vertex = 0; vertex < vertices.size(); ++vertex)
    {
        Bounds &bounds = pieces[find(vertex)];
        const float position[3] = {vertices[vertex].x, vertices[vertex].y, vertices[vertex].z};
        for(unsigned int axis = 0; axis < 3; ++axis)
        {
            bounds.minimum[axis] = std::min(bounds.minimum[axis], position[axis]);
            bounds.maximum[axis] = std::max(bounds.maximum[axis], position[axis]);
        }
    }
    std::unordered_map<std::uint32_t, std::array<float, 4>> spheres;
    spheres.reserve(pieces.size());
    for(const auto &[root, bounds] : pieces)
    {
        std::array<float, 4> sphere{};
        float radius2 = 0.0f;
        for(unsigned int axis = 0; axis < 3; ++axis)
        {
            sphere[axis] = 0.5f * (bounds.minimum[axis] + bounds.maximum[axis]);
            const float half = 0.5f * (bounds.maximum[axis] - bounds.minimum[axis]);
            radius2 += half * half;
        }
        const float radius = std::sqrt(radius2);
        if(radius <= kLampFixtureMaximumRadius)
            sphere[3] = std::max(radius, 0.001f);
        else
            sphere = {};
        spheres.emplace(root, sphere);
    }
    std::vector<std::array<float, 4>> result(vertices.size());
    for(std::uint32_t vertex = 0; vertex < vertices.size(); ++vertex)
        result[vertex] = spheres[find(vertex)];
    return result;
}
} // namespace Priston::Render
