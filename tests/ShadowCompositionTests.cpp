#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLStageRenderer.h"
#include "render/backends/opengl/OpenGLShadowMap.h"
#include "render/passes/ShadowMaterialPolicy.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <stdexcept>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char*) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
using namespace Priston::Render;
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}

GLuint Texture(bool depth, unsigned char value)
{
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if(depth)
    {
        const float z = 0.25f;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, 1, 1, 0, GL_DEPTH_COMPONENT, GL_FLOAT, &z);
    }
    else
    {
        const unsigned char color[] = {value, value, value, 255};
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, color);
    }
    return id;
}
}

int main()
{
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO)) return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    auto* window = SDL_CreateWindow("Shadow composition fixture", 0, 0, 64, 64,
        SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    auto context = window ? SDL_GL_CreateContext(window) : nullptr;
    if(!context) { SDL_DestroyWindow(window); SDL_Quit(); return 77; }
    int status = 0;
    try
    {
        OpenGLRenderBackend backend;
        Require(backend.Initialize(window, 64, 64, false), "backend failed");
        OpenGLStageRenderer renderer;
        Require(renderer.Initialize(&backend), "shader initialization failed");
        GLuint white = Texture(false, 255), mask = Texture(false, 128);
        GLuint depth = Texture(true, 0);
        GLuint depths[] = {depth, depth, depth};
        renderer.SetShadowTextures(depths);
        std::vector<WorldVertex> vertices(3);
        vertices[0].x = -1; vertices[0].y = -1;
        vertices[1].x = 3; vertices[1].y = -1;
        vertices[2].x = -1; vertices[2].y = 3;
        for(auto& vertex : vertices)
        {
            vertex.z = 0.5f;
            for(auto& light : vertex.light) light = 255;
        }
        MeshBatch batch{};
        batch.indexCount = 3;
        batch.descriptor.textureCount = 1;
        batch.descriptor.cullMode = CullMode::None;
        std::vector<MeshBatch> meshBatches{batch};
        std::vector<unsigned> indices{0, 1, 2};
        StageMesh source;
        Require(source.SetData(vertices, indices, meshBatches), "mesh setup failed");
        OpenGLMesh mesh;
        Require(mesh.Upload(&backend, source), "mesh upload failed");
        WorldBatchState state{};
        state.geometry = batch;
        state.texturePresent[0] = true;
        state.baseTextureCount = 1;
        std::vector<WorldBatchState> batches{state};
        std::vector<OpenGLBatchTextureSet> textures(1);
        StageShaderConstants constants{};
        for(int i = 0; i < 4; ++i) constants.worldViewProjection[i * 5] = 1;
        for(int c = 0; c < 3; ++c)
        {
            constants.lightViewProjection[c][14] = 0.5f;
            constants.lightViewProjection[c][15] = 1;
            constants.shadowCascadeCoverage[c] = 0.9f;
        }
        constants.shadowCascadeCoverage[3] = 0.08f;
        constants.shadowParameters[0] = 0.5f;
        constants.shadowParameters[1] = kShadowReceiverDepthBias;
        std::fill_n(constants.shadowCascadeTexel, 3, 1.0f / 256);
        constants.shadowParameters[3] = 3;
        const auto pixel = [] {
            unsigned char color[4]{};
            glReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, color);
            return static_cast<int>(color[0]);
        };
        for(auto mode : {BlendMode::Shadow, BlendMode::InverseShadow})
        {
            backend.Clear(0, 0, 0, 1);
            batches[0].geometry.descriptor.blendMode = BlendMode::Opaque;
            textures[0].stages[0] = white;
            renderer.Draw(&backend, mesh, constants, {}, batches, true, &textures);
            Require(pixel() >= 126 && pixel() <= 129, "receiver did not get its directional shadow");
            batches[0].geometry.descriptor.blendMode = mode;
            textures[0].stages[0] = mask;
            renderer.Draw(&backend, mesh, constants, {}, batches, false, &textures);
            std::printf("blend=%u composed=%d expected=64\n", static_cast<unsigned>(mode), pixel());
            Require(pixel() >= 62 && pixel() <= 66,
                "shadow mask applied directional visibility a second time");
            renderer.Draw(&backend, mesh, constants, {}, batches, false, &textures);
            Require(pixel() >= 30 && pixel() <= 34, "authored overlapping masks were discarded");
        }
        OpenGLShadowMap shadow;
        Require(shadow.Initialize(256), "caster test target failed");
        ShadowBatchState caster{};
        caster.geometry = batch;
        caster.hasBaseTexture = true;
        for(auto mode : {BlendMode::Shadow, BlendMode::InverseShadow, BlendMode::Opaque, BlendMode::Alpha})
        {
            caster.geometry.descriptor.blendMode = mode;
            shadow.BeginCascade(0);
            renderer.DrawShadow(mesh, constants, {caster}, &textures);
            float z = 0;
            glReadPixels(128, 128, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &z);
            const bool maskMaterial = mode == BlendMode::Shadow || mode == BlendMode::InverseShadow;
            Require(maskMaterial ? z > 0.999f : z < 0.6f,
                "shadow mask became an occluder or a real surface stopped casting");
            shadow.EndCascades();
        }
        shadow.Shutdown();
        Require(glGetError() == GL_NO_ERROR, "shadow composition emitted GL error");
        mesh.Shutdown();
        renderer.Shutdown();
        glDeleteTextures(1, &white); glDeleteTextures(1, &mask); glDeleteTextures(1, &depth);
        backend.Shutdown();
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what()); status = 1;
    }
    SDL_GL_DeleteContext(context); SDL_DestroyWindow(window); SDL_Quit();
    return status;
}
