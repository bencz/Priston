#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLActorResources.h"
#include "render/backends/opengl/OpenGLStageResources.h"
#include "render/backends/opengl/OpenGLTextureCache.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/WorldFrameResources.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char*) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}

std::filesystem::path WriteBitmap()
{
    // The asset name is fixed at 64 bytes; do not embed the user's TEMP path.
    const std::filesystem::path path = "pt-world-" + std::to_string(SDL_GetPerformanceCounter()) + ".bmp";
    const std::array<unsigned char, 70> bmp = {
        'B','M',70,0,0,0,0,0,0,0,54,0,0,0,40,0,0,0,2,0,0,0,2,0,0,0,
        1,0,32,0,0,0,0,0,16,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,255,255,0,255,0,255,255,255,255,0,0,255,255,255};
    std::ofstream output(path, std::ios::binary);
    output.write(reinterpret_cast<const char*>(bmp.data()), bmp.size());
    Require(static_cast<bool>(output), "bitmap fixture write failed");
    return path;
}

void TestStageCapture(Priston::Render::OpenGLRenderBackend& backend)
{
    using namespace Priston::Render;
    const auto path = WriteBitmap();
    auto texture = std::make_unique<Priston::Render::TextureReference>();
    std::strncpy(texture->Name, path.string().c_str(), sizeof(texture->Name) - 1);
    auto material = std::make_unique<Priston::Render::EffectMaterial>();
    material->TextureType = SMTEX_TYPE_MULTIMIX;
    material->TextureCounter = 1;
    material->smTexture[0] = texture.get();

    std::vector<WorldVertex> vertices(3);
    vertices[1].x = 0.75f;
    vertices[2].y = 0.75f;
    std::vector<unsigned int> indices{0, 1, 2};
    std::vector<MeshBatch> batches(1);
    batches[0].firstIndex = 0;
    batches[0].indexCount = 3;
    batches[0].legacyMaterial = material.get();
    batches[0].descriptor.textureCount = 1;
    batches[0].descriptor.writesDepth = true;
    StageMesh mesh;
    Require(mesh.SetData(vertices, indices, batches), "stage mesh fixture failed");

    OpenGLTextureCache cache;
    OpenGLStageResources source;
    Require(source.Upload(&backend, &backend, mesh, &cache), "stage upload failed");
    Require(source.UpdateTextures(&backend, &backend, &cache, 0, true), "stage texture upload failed");

    StageShaderConstants constants = {};
    constants.alphaRef = 0.375f;
    constants.colorAdjustment[0] = 0.25f;
    FramePointLights lights = {};
    lights.count = 1;
    lights.lights[0].positionRange[0] = 7.0f;
    WorldFrameResources frames;
    frames.Capture(source, cache, constants, lights, 0, false);
    const auto& first = frames.Get(0);
    Require(first.depthWrite == false && first.constants.alphaRef == 0.375f &&
        first.lights.count == 1 && first.lights.lights[0].positionRange[0] == 7.0f,
        "world constants or lights were not captured");
    Require(first.batches.size() == 1 && first.batches[0].geometry.legacyMaterial == nullptr &&
        first.batches[0].texturePresent[0] && !first.texturePins.empty(),
        "world material metadata was not captured independently");
    const GLuint pinnedTexture = first.textures[0].stages[0];
    const GLuint pinnedBuffer = first.mesh.VertexBuffer();

    const auto overlayPath = path.string() + ".overlay.bmp";
    std::filesystem::copy_file(path, overlayPath);
    Priston::Render::TextureReference overlaySource{};
    Require(overlayPath.size() < sizeof(overlaySource.Name), "overlay fixture name exceeds asset boundary");
    std::strncpy(overlaySource.Name, overlayPath.c_str(), sizeof(overlaySource.Name) - 1);
    const auto overlayHandle = cache.LoadLinear(&backend, &backend, &overlaySource);
    Require(overlayHandle && overlayHandle != pinnedTexture, "overlay texture fixture failed");
    auto actorVertices = mesh.Vertices();
    auto actorIndices = mesh.Indices();
    auto actorBatches = mesh.Batches();
    ActorFrameMesh actorMesh;
    Require(actorMesh.SetData(actorVertices, actorIndices, actorBatches), "overlay mesh fixture failed");
    OpenGLActorResources actor;
    Require(actor.UpdateDeformed(&backend, &backend, actorMesh, 0, &cache), "overlay actor upload failed");
    WorldFrameResources overlays;
    const float anchor[3]{}, offset[2]{0.25f, 0.5f};
    overlays.Capture(actor, cache, constants, lights, anchor, 0, true, false, false, overlayHandle, offset);
    const auto& capturedOverlay = overlays.Get(0);
    Require(capturedOverlay.batches[0].equipmentOverlay &&
        capturedOverlay.batches[0].geometry.legacyMaterial == nullptr &&
        capturedOverlay.batches[0].uvOffset[1][0] == 0.25f &&
        capturedOverlay.textures[0].stages[1] == overlayHandle,
        "equipment overlay was not resolved and pinned at capture");

    constants.alphaRef = 0.875f;
    lights.count = 0;
    material->TextureCounter = 0;
    material->smTexture[0] = nullptr;
    frames.Capture(source, cache, constants, lights, 0, true);
    const auto& second = frames.Get(1);
    Require(first.batches[0].texturePresent[0] && !second.batches[0].texturePresent[0],
        "material mutation changed an earlier capture or was lost in the next one");
    Require(first.constants.alphaRef == 0.375f && first.lights.count == 1 && !first.depthWrite,
        "first world capture changed after later submission");
    Require(second.constants.alphaRef == 0.875f && second.lights.count == 0 && second.depthWrite,
        "second world capture did not retain its submission values");

    source.Shutdown();
    actor.Shutdown();
    cache.Clear();
    material.reset();
    texture.reset();
    mesh.Clear();
    Require(glIsTexture(pinnedTexture) == GL_TRUE, "world texture pin did not survive cache eviction");
    Require(glIsTexture(overlayHandle) == GL_TRUE, "equipment overlay pin did not survive cache eviction");
    overlays.Clear();
    Require(glIsTexture(overlayHandle) == GL_FALSE, "equipment overlay pin leaked after frame release");
    using IsBuffer = GLboolean(APIENTRYP)(GLuint);
    const auto isBuffer = reinterpret_cast<IsBuffer>(SDL_GL_GetProcAddress("glIsBuffer"));
    Require(isBuffer && isBuffer(pinnedBuffer) == GL_TRUE, "world mesh snapshot did not survive source shutdown");
    frames.Clear();
    Require(glIsTexture(pinnedTexture) == GL_FALSE && isBuffer(pinnedBuffer) == GL_FALSE,
        "world frame clear did not release pins");
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    std::filesystem::remove(overlayPath, ignored);
}

std::shared_ptr<const smLib3d::Model> MakeModel()
{
    smLib3d::Asset asset;
    asset.origin = {1, 2, 3};
    asset.meshes.resize(1);
    asset.meshes[0].positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    asset.meshes[0].indices = {0, 1, 2};
    asset.meshes[0].primitives = {{0, 3, smLib3d::NoIndex}};
    return std::make_shared<const smLib3d::Model>(std::move(asset));
}

void TestActorCapture(Priston::Render::OpenGLRenderBackend& backend)
{
    using namespace Priston::Render;
    auto model = MakeModel();
    ActorFrameMesh mesh;
    mesh.InitializeAsset(model, {});
    smLib3d::Pose pose(model);
    POINT3D firstLight = { 0, fONE, 0 };
    POINT3D secondLight = { fONE, 0, 0 };
    OpenGLTextureCache cache;
    OpenGLActorResources resource;
    Require(resource.UpdateAsset(&backend, &backend, mesh, pose, firstLight,
        1, 0, &cache), "first actor update failed");
    Require(resource.IsSkinned() && resource.PaletteData() && resource.NormalMatricesData(),
        "actor fixture did not build skinned state");
    WorldFrameResources frames;
    StageShaderConstants constants = {};
    FramePointLights lights = {};
    const float firstAnchor[3] = { 0.0f, 0.0f, 0.0f };
    frames.Capture(resource, cache, constants, lights, firstAnchor, 0, true);
    const auto& first = frames.Get(0);
    const std::vector<float> firstPalette = first.palette;
    const auto firstNormals = first.normalMatrices;
    Require(first.skinnedGeometry && !firstPalette.empty() && !firstNormals.empty(),
        "actor capture omitted skinned frame state");

    smLib3d::Matrix root;
    root(0, 3) = 4;
    root(0, 0) = 2; // Changes both the pose and its inverse-transpose normals.
    pose.SetRootTransform(root);
    Require(resource.UpdateAsset(&backend, &backend, mesh, pose, secondLight,
        2, 1, &cache), "second actor update failed");
    const float secondAnchor[3] = { 4.0f, 0.0f, 0.0f };
    frames.Capture(resource, cache, constants, lights, secondAnchor, 1, true);
    const auto& second = frames.Get(1);
    Require(first.palette == firstPalette && first.normalMatrices.size() == firstNormals.size() &&
        std::memcmp(first.normalMatrices.data(), firstNormals.data(),
            firstNormals.size() * sizeof(ActorNormalMatrix)) == 0 && first.worldAnchor[0] == 0.0f &&
        first.constants.actorSkinLight[1] == fONE && first.constants.actorSkinLight[3] == 256 &&
        first.constants.actorOrigin[0] == 1 && first.constants.actorOrigin[2] == 3,
        "first actor snapshot changed after same-resource update");
    Require(second.worldAnchor[0] == 4.0f && second.palette != firstPalette &&
        second.normalMatrices.size() == firstNormals.size() &&
        std::memcmp(second.normalMatrices.data(), firstNormals.data(),
            firstNormals.size() * sizeof(ActorNormalMatrix)) != 0 &&
        second.constants.actorSkinLight[0] == fONE && second.constants.actorSkinLight[3] == 128,
        "second actor capture did not retain updated pose and lighting");
    const GLuint vertexBuffer = first.skinnedGeometry->vertexBuffer;
    resource.Shutdown();
    using IsBuffer = GLboolean(APIENTRYP)(GLuint);
    const auto isBuffer = reinterpret_cast<IsBuffer>(SDL_GL_GetProcAddress("glIsBuffer"));
    Require(frames.Get(0).skinnedGeometry && isBuffer && isBuffer(vertexBuffer) == GL_TRUE,
        "actor snapshot did not retain skinned GPU geometry after shutdown");
    frames.Clear();
    Require(isBuffer && isBuffer(vertexBuffer) == GL_FALSE,
        "actor frame clear did not release skinned GPU geometry");
}
}

int main()
{
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO) != 0) return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_Window* window = SDL_CreateWindow("World frame resources", 0, 0, 32, 32, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
    if(!context) { SDL_DestroyWindow(window); SDL_Quit(); return 77; }
    int result = 0;
    try {
        Priston::Render::OpenGLRenderBackend backend;
        Require(backend.Initialize(window, 32, 32, false), "backend initialization failed");
        TestStageCapture(backend);
        TestActorCapture(backend);
        backend.Shutdown();
    } catch(const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); result = 1; }
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
