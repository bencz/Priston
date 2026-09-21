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
static_assert(sizeof(Float3) == 12 && sizeof(Color4) == 16);
static_assert(sizeof(ScreenVertex) == 32 && offsetof(ScreenVertex, tu) == 24);

enum class PrimitiveTopology : std::uint8_t { TriangleList, TriangleStrip, TriangleFan };
enum class BlendFactor : std::uint8_t
{
    Zero, One, SourceColor, InverseSourceColor, SourceAlpha, InverseSourceAlpha
};
enum class ClearTarget : std::uint8_t { Depth, ColorAndDepth };

// Projected CPU geometry has four position floats, optional packed colors,
// then 0..8 float2 UVs. Layout is explicit; there is no API-specific FVF mask.
struct ProjectedVertexLayout
{
    unsigned int textureCoordinateCount = 1;
    bool diffuse = true;
    bool specular = true;

    constexpr std::size_t Stride() const
    {
        return 16u + (diffuse ? 4u : 0u) + (specular ? 4u : 0u) +
            static_cast<std::size_t>(textureCoordinateCount) * 8u;
    }

    constexpr bool Valid() const { return textureCoordinateCount <= 8; }
};

inline bool ValidateProjectedInput(PrimitiveTopology topology, ProjectedVertexLayout layout,
    const void* vertices, std::size_t vertexCount, std::size_t byteLength,
    std::size_t* triangleVertexCount = nullptr)
{
    if(!vertices || !layout.Valid() || vertexCount < 3 || vertexCount > byteLength / layout.Stride())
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
