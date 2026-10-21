#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLStageRenderer.h"
#include "render/backends/opengl/OpenGLShadowMap.h"
#include "render/backends/opengl/OpenGLVertexArray.h"
#include "render/scene/SkinnedBounds.h"
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision"); }
DWORD GetSpeedSum(char*) { throw std::runtime_error("unexpected asset hash"); }
DWORD dwPlayTime = 0;

namespace
{
using namespace Priston::Render;
constexpr unsigned actorCount = 100, boneCount = 16;
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}
std::uint64_t Hash(const void* data, std::size_t bytes)
{
    auto* input = static_cast<const unsigned char*>(data);
    std::uint64_t hash = 1469598103934665603ull;
    for(std::size_t i = 0; i < bytes; ++i) hash = (hash ^ input[i]) * 1099511628211ull;
    return hash;
}
struct Fixture
{
    OpenGLRenderBackend backend;
    OpenGLStageRenderer renderer;
    OpenGLShadowMap shadow;
    GLuint vao = 0, vbo = 0, ibo = 0, texture = 0;
    SkinnedBounds bounds;
    std::vector<MeshBatch> batches{1};
    std::vector<float> palette = std::vector<float>(boneCount * 16);
    std::array<std::vector<float>, actorCount> framePalettes;
    std::array<MeshBatch, actorCount> frameGeometry;
    std::array<ActorNormalMatrix, boneCount> lighting{};
    std::vector<WorldBatchState> world{1};
    std::vector<ShadowBatchState> caster{1};
    std::vector<OpenGLBatchTextureSet> textures{1};
    StageShaderConstants constants{};
    bool allVisible = false;

    void Initialize(SDL_Window* window)
    {
        Require(backend.Initialize(window, 128, 128, false), "backend failed");
        Require(renderer.Initialize(&backend) && shadow.Initialize(256), "renderer/shadow failed");
        std::vector<SkinnedVertex> vertices;
        std::vector<unsigned> indices;
        for(unsigned bone = 0; bone < boneCount; ++bone)
            for(unsigned triangle = 0; triangle < 4; ++triangle)
                for(unsigned corner = 0; corner < 3; ++corner)
                {
                    SkinnedVertex vertex{};
                    vertex.position[0] = float(bone % 4) * 0.015f + (corner == 1 ? 0.01f : 0);
                    vertex.position[1] = float(bone / 4) * 0.015f + (corner == 2 ? 0.01f : 0);
                    vertex.position[2] = triangle * 0.0001f;
                    vertex.joints[0] = static_cast<float>(bone);
                    vertex.weights[0] = 1;
                    for(auto &channel : vertex.light) channel = 255;
                    indices.push_back(static_cast<unsigned>(vertices.size()));
                    vertices.push_back(vertex);
                }
        batches[0].indexCount = static_cast<unsigned>(indices.size());
        batches[0].descriptor.textureCount = 1;
        batches[0].descriptor.cullMode = CullMode::None;
        bounds.Build(vertices, indices, batches);
        for(auto& values : framePalettes) values.resize(palette.size());
        glGenBuffers(1, &vbo); glGenBuffers(1, &ibo);
        Require(CreateSkinnedVertexArray(vbo, ibo, &vao), "VAO failed");
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(SkinnedVertex), vertices.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned), indices.data(), GL_STATIC_DRAW);
        glBindVertexArray(0);
        glGenTextures(1, &texture); glBindTexture(GL_TEXTURE_2D, texture);
        const unsigned char white[] = {255,255,255,255};
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        textures[0].stages[0] = texture;
        world[0].texturePresent[0] = true;
        world[0].baseTextureCount = 1;
        caster[0].hasBaseTexture = true;
        for(int axis = 0; axis < 4; ++axis) constants.worldViewProjection[axis * 5] = 1;
    }
    void Pose(unsigned actor, unsigned frame, bool cull)
    {
        const float x = allVisible || actor < 20 ? -0.9f + float(actor % 20) * 0.09f : 3.0f + actor * 0.05f;
        for(unsigned bone = 0; bone < boneCount; ++bone)
        {
            auto* matrix = palette.data() + bone * 16;
            std::fill(matrix, matrix + 16, 0);
            const float angle = (frame + bone) * 0.01f;
            matrix[0] = matrix[5] = std::cos(angle);
            matrix[1] = std::sin(angle); matrix[4] = -matrix[1];
            matrix[10] = matrix[15] = 1;
            matrix[12] = x;
            matrix[13] = -0.8f + (actor % 5) * 0.3f;
            matrix[14] = 0.5f;
        }
        if(cull) bounds.Update(palette, batches);
        else batches[0].hasBounds = false;
        world[0].geometry = caster[0].geometry = batches[0];
    }
    std::array<std::uint64_t, 4> Frame(bool cull, unsigned frame, bool readback, bool reusePalettes = false)
    {
        renderer.ResetStatistics();
        renderer.BeginFrame();
        backend.Clear(0,0,0,1);
        constants.worldViewProjection[0] = 1;
        const float anchor[3] = {};
        // Match frame ownership: evaluate each pose/bound once, then reuse the
        // immutable snapshot in the camera and all three cascade passes.
        for(unsigned actor = 0; actor < actorCount; ++actor)
        {
            Pose(actor, frame, cull);
            std::copy(palette.begin(), palette.end(), framePalettes[actor].begin());
            frameGeometry[actor] = batches[0];
        }
        for(unsigned actor = 0; actor < actorCount; ++actor)
        {
            world[0].geometry = frameGeometry[actor];
            renderer.DrawSkinned(&backend, vao, world, framePalettes[actor].data(), lighting.data(), boneCount,
                constants, {}, anchor, true, &textures, reusePalettes ? actor + 1 : 0);
        }
        std::array<std::uint64_t, 4> hashes{};
        if(readback)
        {
            std::vector<unsigned char> pixels(128 * 128 * 4);
            glReadPixels(0, 0, 128, 128, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            bool visible = false;
            for(std::size_t i = 0; i < pixels.size(); i += 4) visible |= pixels[i] != 0;
            Require(visible, "fixture did not draw visible actors");
            hashes[0] = Hash(pixels.data(), pixels.size());
        }
        for(unsigned cascade = 0; cascade < 3; ++cascade)
        {
            shadow.BeginCascade(cascade);
            // Different light volumes retain casters outside the camera.
            constants.worldViewProjection[0] = 1.0f / float(2u << cascade);
            for(unsigned actor = 0; actor < actorCount; ++actor)
            {
                caster[0].geometry = frameGeometry[actor];
                renderer.DrawSkinnedShadow(vao, caster, framePalettes[actor].data(), boneCount, constants, &textures,
                    reusePalettes ? actor + 1 : 0);
            }
            if(readback)
            {
                std::vector<float> pixels(256 * 256);
                glReadPixels(0, 0, 256, 256, GL_DEPTH_COMPONENT, GL_FLOAT, pixels.data());
                hashes[cascade + 1] = Hash(pixels.data(), pixels.size() * sizeof(float));
            }
            shadow.EndCascades();
        }
        return hashes;
    }
    void Shutdown()
    {
        glDeleteTextures(1, &texture); glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo); glDeleteBuffers(1, &ibo);
        shadow.Shutdown(); renderer.Shutdown(); backend.Shutdown();
    }
};
}

int main(int argc, char** argv)
{
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO)) return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    auto* window = SDL_CreateWindow("Skinned visibility", 0, 0, 128, 128, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    auto context = window ? SDL_GL_CreateContext(window) : nullptr;
    if(!context) { SDL_DestroyWindow(window); SDL_Quit(); return 77; }
    int result = 0;
    try
    {
        Fixture fixture;
        fixture.Initialize(window);
        const auto reference = fixture.Frame(false, 0, true);
        const auto before = fixture.renderer.Statistics();
        const auto optimized = fixture.Frame(true, 0, true);
        const auto after = fixture.renderer.Statistics();
        Require(reference == optimized, "animated camera/cascade clipping changed pixels or depth");
        Require(after.submittedDraws < before.submittedDraws && after.shadowDraws < before.shadowDraws,
            "bounds failed to eliminate clipped draws");
        Require(after.actorPaletteBytes < before.actorPaletteBytes, "rejected actors still uploaded palettes");
        Require(after.shadowDraws > after.submittedDraws * 3, "off-camera shadow casters disappeared");
        Require(fixture.Frame(true, 0, true, true) == optimized, "Palette reuse changed camera/cascade pixels");
        Require(fixture.renderer.Statistics().actorPaletteBytes < after.actorPaletteBytes,
            "Cascades did not reuse captured position palettes");
        std::printf("worldHash=%llu shadowHashes=%llu/%llu/%llu\n", (unsigned long long)reference[0],
            (unsigned long long)reference[1], (unsigned long long)reference[2], (unsigned long long)reference[3]);
        std::printf("reference/culled world=%llu/%llu shadows=%llu/%llu paletteBytes=%llu/%llu\n",
            (unsigned long long)before.submittedDraws, (unsigned long long)after.submittedDraws,
            (unsigned long long)before.shadowDraws, (unsigned long long)after.shadowDraws,
            (unsigned long long)before.actorPaletteBytes, (unsigned long long)after.actorPaletteBytes);
        for(bool allVisible : {false, true})
        {
            fixture.allVisible = allVisible;
            for(unsigned frame : {1u, 37u, 140u})
                Require(fixture.Frame(false, frame, true) == fixture.Frame(true, frame, true, true),
                    "animation or visibility population changed camera/cascade pixels");
        }
        fixture.allVisible = false;
        // One fully clipped actor: no palette uploads in either color or light pass.
        fixture.constants.worldViewProjection[0] = 1;
        fixture.Pose(99, 0, true);
        fixture.renderer.ResetStatistics();
        fixture.renderer.BeginFrame();
        const float anchor[3] = {};
        fixture.renderer.DrawSkinned(&fixture.backend, fixture.vao, fixture.world, fixture.palette.data(),
            fixture.lighting.data(), boneCount, fixture.constants, {}, anchor, true, &fixture.textures, 1);
        fixture.shadow.BeginCascade(0);
        fixture.renderer.DrawSkinnedShadow(fixture.vao, fixture.caster, fixture.palette.data(), boneCount,
            fixture.constants, &fixture.textures, 1);
        fixture.shadow.EndCascades();
        Require(fixture.renderer.Statistics().actorPaletteUpdates == 0, "empty actor draw uploaded palette");
        if(argc == 2 && std::string(argv[1]) == "--benchmark")
        {
            const auto finish = reinterpret_cast<void(APIENTRY*)()>(SDL_GL_GetProcAddress("glFinish"));
            Require(finish != nullptr, "completion function unavailable");
            for(bool allVisible : {false, true})
            {
                fixture.allVisible = allVisible;
                for(bool cull : {false, true})
                {
                    for(bool reuse : {false, true})
                        for(unsigned frame = 0; frame < 15; ++frame) fixture.Frame(cull, frame, false, reuse);
                    finish();
                    // Alternate the paired measurements to avoid assigning
                    // driver warmup/clock drift to one palette policy.
                    for(unsigned sample = 0; sample < 10; ++sample)
                    for(unsigned order = 0; order < 2; ++order)
                    {
                        const bool reuse = ((sample + order) & 1u) != 0;
                        const auto start = std::chrono::steady_clock::now();
                        for(unsigned frame = 0; frame < 30; ++frame) fixture.Frame(cull, frame, false, reuse);
                        finish();
                        const auto ms = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - start).count() / 30;
                        std::printf("allVisible=%d cull=%d reuse=%d sample=%u ms=%.6f\n", allVisible, cull, reuse, sample, ms);
                    }
                }
            }
        }
        Require(glGetError() == GL_NO_ERROR, "skinned visibility emitted GL error");
        fixture.Shutdown();
    }
    catch(const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); result = 1; }
    SDL_GL_DeleteContext(context); SDL_DestroyWindow(window); SDL_Quit();
    return result;
}
