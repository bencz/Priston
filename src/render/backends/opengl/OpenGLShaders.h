#pragma once

#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/shared/CompiledShader.h"

namespace Priston::Render
{
// Links a program from two stages built by PristonShaderCompiler. Texture
// units, uniform block bindings and attribute locations are explicit in the
// generated GLSL. Zero on failure.
GLuint LinkOpenGLProgram(const CompiledShader &vertex, const CompiledShader &fragment, const char *label);

// True when the program has the uniform block with exactly expectedSize bytes,
// the size of its C++ mirror.
bool CheckOpenGLUniformBlock(GLuint program, const char *label, const char *block, GLint expectedSize);
} // namespace Priston::Render
