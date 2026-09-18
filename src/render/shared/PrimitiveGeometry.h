#pragma once

#include "presentation/ui/UiSprite.h"
#include "render/scene/ProjectedPrimitive.h"
#include <vector>

namespace Priston::Render
{
inline float EncodeArgument(const ProjectedTextureArgument &argument)
{
    unsigned int encoded = static_cast<unsigned int>(argument.source);
    if (argument.complement)
        encoded |= 4u;
    if (argument.alphaReplicate)
        encoded |= 8u;
    return static_cast<float>(encoded);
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
