#include "render/backends/opengl/OpenGLShaders.h"

#include "core/diagnostics/Log.h"

namespace Priston::Render
{
namespace
{
GLuint CompileStage(GLenum type, const CompiledShader &shader, const char *label)
{
    const GLuint stage = glCreateShader(type);
    if (!stage) return 0;
    const auto *source = static_cast<const GLchar *>(shader.code);
    const GLint length = static_cast<GLint>(shader.size);
    glShaderSource(stage, 1, &source, &length);
    glCompileShader(stage);
    GLint ok = GL_FALSE;
    glGetShaderiv(stage, GL_COMPILE_STATUS, &ok);
    if (ok == GL_TRUE) return stage;
    char log[2048] = {};
    glGetShaderInfoLog(stage, sizeof(log), nullptr, log);
    Log::getInstance()->output(LOG_ERROR, "OpenGL %s shader %s compile failed: %s", label, shader.name, log);
    glDeleteShader(stage);
    return 0;
}
} // namespace

GLuint LinkOpenGLProgram(const CompiledShader &vertex, const CompiledShader &fragment, const char *label)
{
    const GLuint vertexStage = CompileStage(GL_VERTEX_SHADER, vertex, label);
    const GLuint fragmentStage = vertexStage ? CompileStage(GL_FRAGMENT_SHADER, fragment, label) : 0;
    if (!fragmentStage)
    {
        if (vertexStage) glDeleteShader(vertexStage);
        return 0;
    }
    GLuint program = glCreateProgram();
    glAttachShader(program, vertexStage);
    glAttachShader(program, fragmentStage);
    glLinkProgram(program);
    glDeleteShader(vertexStage);
    glDeleteShader(fragmentStage);
    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE)
    {
        char log[2048] = {};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        Log::getInstance()->output(LOG_ERROR, "OpenGL %s program link failed: %s", label, log);
        glDeleteProgram(program);
        return 0;
    }
    return program;
}

bool CheckOpenGLUniformBlock(GLuint program, const char *label, const char *block, GLint expectedSize)
{
    const GLuint index = glGetUniformBlockIndex(program, block);
    if (index == GL_INVALID_INDEX)
    {
        Log::getInstance()->output(LOG_ERROR, "OpenGL %s program is missing uniform block %s", label, block);
        return false;
    }
    GLint size = 0;
    glGetActiveUniformBlockiv(program, index, GL_UNIFORM_BLOCK_DATA_SIZE, &size);
    if (size == expectedSize) return true;
    Log::getInstance()->output(LOG_ERROR, "OpenGL %s block %s has %d bytes; renderer contract requires %d",
        label, block, size, expectedSize);
    return false;
}
} // namespace Priston::Render
