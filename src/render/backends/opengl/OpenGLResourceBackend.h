#pragma once

#include "render/backends/opengl/OpenGLMesh.h"
#include "render/backends/opengl/OpenGLSkinnedGeometry.h"
#include "render/backends/opengl/OpenGLTextureCache.h"

namespace Priston::Render
{
struct OpenGLResourceBackend
{
    using Device = OpenGLRenderBackend;
    using Context = OpenGLRenderBackend;
    using Mesh = OpenGLMesh;
    using SkinnedGeometry = OpenGLSkinnedGeometry;
    using TextureCache = OpenGLTextureCache;
    using TextureHandle = GLuint;
    using BufferHandle = GLuint;
    static constexpr const char *Name = "OpenGL";
    static constexpr std::size_t StageUploadBudget = 4; // 0 completes all uploads.
    static TextureHandle LoadTexture(Device *device, Context *context, TextureCache *cache,
                                     const Priston::Render::TextureReference *texture, const void *owner)
    {
        return cache->Load(device, context, texture, false, owner);
    }
    static std::shared_ptr<SkinnedGeometry> UploadSkinned(Device *device, const std::vector<SkinnedVertex> &vertices,
                                                          const std::vector<unsigned int> &indices);
};
} // namespace Priston::Render
