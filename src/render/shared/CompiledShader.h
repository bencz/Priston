#pragma once

#include <cstddef>

namespace Priston::Render
{
// Vulkan descriptor kinds of a shader binding (descriptor set 0).
enum class ShaderBindingType : unsigned char
{
    UniformBuffer,
    CombinedImageSampler,
    UniformTexelBuffer
};

// One Vulkan descriptor binding: uniform blocks keep their source binding,
// textures are offset by kVulkanTextureBindingBase (GLSL and Direct3D keep
// blocks and textures in separate binding namespaces, Vulkan does not).
// The view type a combined image sampler expects.
enum class ShaderImageDimension : unsigned char
{
    None,
    Image2D,
    Image2DArray,
    Cube,
    CubeArray,
    Image3D
};

struct ShaderBinding
{
    unsigned int binding;
    ShaderBindingType type;
    unsigned int count;
    ShaderImageDimension dimension;
};

inline constexpr unsigned int kVulkanTextureBindingBase = 8;

// One stage of a program built from src/render/shaders by PristonShaderCompiler:
// DXBC for D3D11, NUL-terminated GLSL 4.60 for OpenGL (size excludes the NUL),
// or SPIR-V words for Vulkan with its descriptor bindings. Texture, sampler and
// uniform block bindings and vertex attribute locations are those written in
// the source (Vulkan textures offset as above).
struct CompiledShader
{
    const void *code;
    std::size_t size;
    const char *name;
    const ShaderBinding *bindings = nullptr;
    std::size_t bindingCount = 0;
};
} // namespace Priston::Render
