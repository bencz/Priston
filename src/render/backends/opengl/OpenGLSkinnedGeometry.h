#pragma once

#include "render/backends/opengl/OpenGLHeaders.h"

namespace Priston::Render
{
// Immutable GPU generation. Frame leases are released before device teardown.
struct OpenGLSkinnedGeometry
{
    OpenGLSkinnedGeometry(GLuint vertexArrayValue, GLuint vertexBufferValue, GLuint indexBufferValue) : vertexArray(vertexArrayValue), vertexBuffer(vertexBufferValue), indexBuffer(indexBufferValue) {}
    OpenGLSkinnedGeometry(const OpenGLSkinnedGeometry&) = delete;
    OpenGLSkinnedGeometry& operator=(const OpenGLSkinnedGeometry&) = delete;
    ~OpenGLSkinnedGeometry()
    {
        if(vertexArray) glDeleteVertexArrays(1, &vertexArray);
        if(vertexBuffer) glDeleteBuffers(1, &vertexBuffer);
        if(indexBuffer) glDeleteBuffers(1, &indexBuffer);
    }
    GLuint vertexArray;
    GLuint vertexBuffer;
    GLuint indexBuffer;
};
}
