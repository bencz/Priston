#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

namespace Priston::Render
{
// CPU-side contracts. Neither these types nor their enumerators are graphics
// API constants or serialized model records.
struct Float3 { float x = 0, y = 0, z = 0; };
struct Color4 { float r = 0, g = 0, b = 0, a = 0; };

struct ScreenVertex
{
    float sx, sy, sz, rhw;
    std::uint32_t color, specular; // Packed ARGB, not the GPU's packed RGBA.
    float tu, tv;
};
// Fixed CPU geometry contract, not a serialized record or selectable layout.
// Unused UV pairs and overflow colors are explicitly initialized by producers.
struct ProjectedMeshVertex
{
    float sx = 0, sy = 0, sz = 0, rhw = 1;
    std::uint32_t color = 0xffffffffu, specular = 0;
    float uv[8][2] = {};
};
static_assert(sizeof(Float3) == 12 && sizeof(Color4) == 16);
static_assert(sizeof(ScreenVertex) == 32 && offsetof(ScreenVertex, tu) == 24);
static_assert(sizeof(ProjectedMeshVertex) == 88 && offsetof(ProjectedMeshVertex, uv) == 24);

enum class PrimitiveTopology : std::uint8_t { TriangleList, TriangleStrip, TriangleFan };
enum class BlendFactor : std::uint8_t
{
    Zero, One, SourceColor, InverseSourceColor, SourceAlpha, InverseSourceAlpha
};
enum class ClearTarget : std::uint8_t { Depth, ColorAndDepth };

inline bool ValidatePrimitiveCount(PrimitiveTopology topology,
    std::size_t vertexCount, std::size_t capacity,
    std::size_t* triangleVertexCount = nullptr)
{
    if(vertexCount < 3 || vertexCount > capacity)
        return false;
    std::size_t outputCount = 0;
    switch(topology)
    {
    case PrimitiveTopology::TriangleList:
        if(vertexCount % 3 != 0)
            return false;
        outputCount = vertexCount;
        break;
    case PrimitiveTopology::TriangleStrip:
    case PrimitiveTopology::TriangleFan:
        if(vertexCount - 2 > std::numeric_limits<std::size_t>::max() / 3)
            return false;
        outputCount = (vertexCount - 2) * 3;
        break;
    default:
        return false;
    }
    if(triangleVertexCount)
        *triangleVertexCount = outputCount;
    return true;
}
}
