#pragma once

#include <cstddef>
#include <cstdint>

namespace Priston::Render
{
// The backend records successful uploads and issued draws at their native API
// boundary. Counting rules are shared; a failed draw may still have uploaded data.
struct StreamDrawStatistics
{
    std::uint64_t draws = 0, triangles = 0, vertexBytes = 0;

    void Upload(std::size_t count, std::size_t stride)
    {
        vertexBytes += static_cast<std::uint64_t>(count) * stride;
    }
    void Draw(std::size_t count)
    {
        ++draws;
        triangles += count / 3;
    }
};
}
