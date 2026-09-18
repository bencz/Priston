#pragma once

#include "render/backends/opengl/OpenGLResourceBackend.h"
#include "render/shared/ActorResources.h"

namespace Priston::Render
{
class OpenGLActorResources : public ActorResources<OpenGLResourceBackend>
{
  public:
    GLuint SkinnedVertexArray() const
    {
        const auto *geometry = GeometryData();
        return geometry ? geometry->vertexArray : 0;
    }
};
}
