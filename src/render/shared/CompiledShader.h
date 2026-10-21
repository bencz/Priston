#pragma once

#include <cstddef>

namespace Priston::Render
{
// One stage of a program built from src/render/shaders by PristonShaderCompiler:
// DXBC for D3D11, or NUL-terminated GLSL 4.60 for OpenGL (size excludes the NUL).
// Texture, sampler and uniform block bindings and vertex attribute locations
// are those written in the source.
struct CompiledShader
{
    const void *code;
    std::size_t size;
    const char *name;
};
} // namespace Priston::Render
