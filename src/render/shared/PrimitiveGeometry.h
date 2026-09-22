#pragma once

#include "presentation/ui/UiSprite.h"
#include "render/scene/ProjectedPrimitive.h"
#include "render/bridge/RenderTypes.h"
#include <array>
#include <vector>

namespace Priston::Render
{
inline std::array<float, 2> ProjectedUv(const ScreenVertex& vertex, unsigned coordinate)
{
    return coordinate == 0 ? std::array<float, 2>{vertex.tu, vertex.tv} : std::array<float, 2>{};
}

inline std::array<float, 2> ProjectedUv(const ProjectedMeshVertex& vertex, unsigned coordinate)
{
    return coordinate < 8 ? std::array<float, 2>{vertex.uv[coordinate][0], vertex.uv[coordinate][1]}
        : std::array<float, 2>{};
}

// The caller validates counts before expansion. Strips preserve the authored
// winding; fans anchor at vertex zero. This is shared CPU primitive assembly.
template<typename Append>
void ExpandPrimitive(PrimitiveTopology topology, std::size_t count, Append append)
{
    if(topology == PrimitiveTopology::TriangleList)
        for(std::size_t i = 0; i < count; ++i) append(i);
    else
        for(std::size_t i = 2; i < count; ++i)
        {
            if(topology == PrimitiveTopology::TriangleFan) { append(0); append(i - 1); }
            else if(i & 1u) { append(i - 1); append(i - 2); }
            else { append(i - 2); append(i - 1); }
            append(i);
        }
}

inline void AppendUiQuad(std::vector<UiSpriteVertex> &vertices, const UiRect &dst, float u0, float v0, float u1,
                         float v1, unsigned int rgba, float additive)
{
    const unsigned int channel = static_cast<unsigned int>(additive * 255.0f + 0.5f) & 0xffu;
    const unsigned int specular = channel | (channel << 8u) | (channel << 16u);
    const UiSpriteVertex tl = {{dst.x, dst.y, 0.0f}, {u0, v0}, rgba, specular};
    const UiSpriteVertex tr = {{dst.x + dst.w, dst.y, 0.0f}, {u1, v0}, rgba, specular};
    const UiSpriteVertex bl = {{dst.x, dst.y + dst.h, 0.0f}, {u0, v1}, rgba, specular};
    const UiSpriteVertex br = {{dst.x + dst.w, dst.y + dst.h, 0.0f}, {u1, v1}, rgba, specular};
    vertices.insert(vertices.end(), {tl, tr, bl, bl, tr, br});
}
} // namespace Priston::Render
