#include "render/backends/opengl/OpenGLResourceBackend.h"
#include "render/backends/opengl/OpenGLVertexArray.h"

namespace Priston::Render
{
std::shared_ptr<OpenGLSkinnedGeometry> OpenGLResourceBackend::UploadSkinned(Device *,
                                                                            const std::vector<SkinnedVertex> &vertices,
                                                                            const std::vector<unsigned int> &indices)
{
    auto geometry = std::make_shared<OpenGLSkinnedGeometry>(0, 0, 0);
    glGenBuffers(1, &geometry->vertexBuffer);
    glGenBuffers(1, &geometry->indexBuffer);
    if (!geometry->vertexBuffer || !geometry->indexBuffer ||
        !CreateSkinnedVertexArray(geometry->vertexBuffer, geometry->indexBuffer, &geometry->vertexArray))
    {

        return {};
    }

    GLint previousVertexArray = 0;
    GLint previousVertexBuffer = 0;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVertexArray);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousVertexBuffer);
    glBindVertexArray(geometry->vertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, geometry->vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(SkinnedVertex)), vertices.data(),
                 GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, geometry->indexBuffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size() * sizeof(unsigned int)),
                 indices.data(), GL_STATIC_DRAW);
    glBindVertexArray(static_cast<GLuint>(previousVertexArray));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousVertexBuffer));

    if (glGetError() != GL_NO_ERROR)
        return {};

    return geometry;
}
} // namespace Priston::Render
