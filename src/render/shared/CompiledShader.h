#pragma once

#include <cstddef>

namespace Priston::Render
{
// Vulkan descriptor kinds of a shader binding (descriptor set 0).
enum class ShaderBindingType : unsigned char
{
    UniformBuffer,
    CombinedImageSampler,
    UniformTexelBuffer,
    StorageBuffer,
    AccelerationStructure,
    // Read and written by the shader, in the general layout.
    StorageImage
};

// One Vulkan descriptor binding: uniform blocks keep their source binding,
// textures are offset by kVulkanTextureBindingBase (the sources number blocks
// and textures separately, Vulkan has one binding namespace).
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
// SPIR-V words with the stage's descriptor bindings. Uniform block bindings and
// vertex attribute locations are those written in the source; textures are
// offset as above.
struct CompiledShader
{
    const void *code;
    std::size_t size;
    const char *name;
    const ShaderBinding *bindings = nullptr;
    std::size_t bindingCount = 0;
    // Reads the ray-traced scene's texture array (descriptor set 1, binding 0).
    bool sceneTextures = false;
};
} // namespace Priston::Render
