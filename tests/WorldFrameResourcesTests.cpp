#include "render/backends/BackendTypes.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/WorldFrameResources.h"
#include "RenderTestMain.h"

#include <array>
#include <chrono>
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
    const std::filesystem::path path = "pt-world-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".bmp";
    const std::array<unsigned char, 70> bmp = {
        'B','M',70,0,0,0,0,0,0,0,54,0,0,0,40,0,0,0,2,0,0,0,2,0,0,0,
        1,0,32,0,0,0,0,0,16,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,255,255,0,255,0,255,255,255,255,0,0,255,255,255};
    std::ofstream output(path, std::ios::binary);
    output.write(reinterpret_cast<const char*>(bmp.data()), bmp.size());
    Require(static_cast<bool>(output), "bitmap fixture write failed");
    return path;
}

void TestStageCapture(Priston::Render::ModernRenderBackend& backend)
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

    ModernTextureCache cache;
    ModernStageResources source;
    Require(source.Upload(backend.Device(), backend.Context(), mesh, &cache), "stage upload failed");
    Require(source.UpdateTextures(backend.Device(), backend.Context(), &cache, 0), "stage texture upload failed");

    StageShaderConstants constants = {};
    constants.alphaRef = 0.375f;
    constants.colorAdjustment[0] = 0.25f;
    FramePointLights lights = {};
    lights.count = 1;
    lights.lights[0].positionRange[0] = 7.0f;
    lights.revision = 5;
    WorldFrameResources frames;
    frames.Capture(source, cache, constants, lights, 0, false);
    const auto& first = frames.Get(0);
    Require(first.depthWrite == false && first.constants.alphaRef == 0.375f &&
        first.Lights().count == 1 && first.Lights().lights[0].positionRange[0] == 7.0f,
        "world constants or lights were not captured");
    Require(first.batches.size() == 1 && first.batches[0].geometry.legacyMaterial == nullptr &&
        first.batches[0].texturePresent[0] && !first.texturePins.empty(),
        "world material metadata was not captured independently");
    // A reused snapshot names its own lights, not those of its earlier capture.
    {
        WorldFrameResources reused;
        reused.Capture(source, cache, constants, lights, 0, false);
        reused.Clear();
        auto oneOff = lights;
        oneOff.revision = 0;
        reused.Capture(source, cache, constants, oneOff, 0, false);
        Require(reused.Get(0).Lights().revision == 0, "a reused snapshot kept an earlier capture's light revision");
        // The snapshots of a frame share one copy of a list with a revision; a one-off list keeps its own.
        reused.Capture(source, cache, constants, lights, 0, false);
        reused.Capture(source, cache, constants, lights, 0, true);
        reused.Capture(source, cache, constants, oneOff, 0, false);
        Require(reused.Get(1).lights == reused.Get(2).lights && reused.Get(3).lights != reused.Get(0).lights &&
            reused.Get(1).Lights().count == 1 && reused.Get(1).Lights().lights[0].positionRange[0] == 7.0f &&
            reused.Get(3).Lights().lights[0].positionRange[0] == 7.0f, "the frame's snapshots did not share their lights");
        reused.Clear();
    }
    const ModernTextureHandle pinnedTexture = first.textures[0].stages[0];
    const auto pinnedBuffer = first.mesh.VertexBuffer();

    const auto overlayPath = path.string() + ".overlay.bmp";
    std::filesystem::copy_file(path, overlayPath);
    Priston::Render::TextureReference overlaySource{};
    Require(overlayPath.size() < sizeof(overlaySource.Name), "overlay fixture name exceeds asset boundary");
    std::strncpy(overlaySource.Name, overlayPath.c_str(), sizeof(overlaySource.Name) - 1);
    const auto overlayHandle = cache.LoadLinear(backend.Device(), backend.Context(), &overlaySource);
    Require(overlayHandle && overlayHandle != pinnedTexture, "overlay texture fixture failed");
    auto actorVertices = mesh.Vertices();
    auto actorIndices = mesh.Indices();
    auto actorBatches = mesh.Batches();
    ActorFrameMesh actorMesh;
    Require(actorMesh.SetData(actorVertices, actorIndices, actorBatches), "overlay mesh fixture failed");
    ModernActorResources actor;
    Require(actor.UpdateDeformed(backend.Device(), backend.Context(), actorMesh, 0, &cache), "overlay actor upload failed");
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
    // Changed lights take a new revision, as the bridge's do.
    lights.count = 0;
    lights.revision = 6;
    material->TextureCounter = 0;
    material->smTexture[0] = nullptr;
    frames.Capture(source, cache, constants, lights, 0, true);
    const auto& second = frames.Get(1);
    Require(first.batches[0].texturePresent[0] && !second.batches[0].texturePresent[0],
        "material mutation changed an earlier capture or was lost in the next one");
    Require(first.constants.alphaRef == 0.375f && first.Lights().count == 1 && !first.depthWrite,
        "first world capture changed after later submission");
    Require(second.constants.alphaRef == 0.875f && second.Lights().count == 0 && second.depthWrite,
        "second world capture did not retain its submission values");

    source.Shutdown();
    actor.Shutdown();
    cache.Clear();
    material.reset();
    texture.reset();
    mesh.Clear();
    Require(pinnedBuffer && first.mesh.VertexBuffer() == pinnedBuffer &&
        first.textures[0].stages[0] == pinnedTexture && !first.texturePins.empty() &&
        capturedOverlay.textures[0].stages[1] == overlayHandle && !capturedOverlay.texturePins.empty(),
        "world snapshot lost its geometry or texture pins after source release");
    Require(first.Lights().revision == 5 && second.Lights().revision == 6, "the snapshot lost its lights' revision");
    overlays.Clear();
    frames.Clear();
    Require(overlays.Size() == 0 && frames.Size() == 0, "world frame clear retained snapshots");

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

void TestActorCapture(Priston::Render::ModernRenderBackend& backend)
{
    using namespace Priston::Render;
    auto model = MakeModel();
    ActorFrameMesh mesh;
    mesh.InitializeAsset(model, {});
    smLib3d::Pose pose(model);
    POINT3D firstLight = { 0, fONE, 0 };
    POINT3D secondLight = { fONE, 0, 0 };
    ModernTextureCache cache;
    ModernActorResources resource;
    Require(resource.UpdateAsset(backend.Device(), backend.Context(), mesh, pose, firstLight,
        1, 0, &cache), "first actor update failed");
    Require(resource.IsSkinned() && resource.PaletteData(),
        "actor fixture did not build skinned state");
    WorldFrameResources frames;
    StageShaderConstants constants = {};
    FramePointLights lights = {};
    const float firstAnchor[3] = { 0.0f, 0.0f, 0.0f };
    frames.Capture(resource, cache, constants, lights, firstAnchor, 0, true);
    const auto& first = frames.Get(0);
    const std::vector<float> firstPalette = first.palette;
    Require(first.skinnedGeometry && !firstPalette.empty() && firstPalette.size() % kSkinningPaletteFloats == 0,
        "actor capture omitted skinned frame state");

    smLib3d::Matrix root;
    root(0, 3) = 4;
    root(0, 0) = 2; // Changes the pose's linear part, which the shader also takes the normals through.
    pose.SetRootTransform(root);
    Require(resource.UpdateAsset(backend.Device(), backend.Context(), mesh, pose, secondLight,
        2, 1, &cache), "second actor update failed");
    const float secondAnchor[3] = { 4.0f, 0.0f, 0.0f };
    frames.Capture(resource, cache, constants, lights, secondAnchor, 1, true);
    const auto& second = frames.Get(1);
    Require(first.palette == firstPalette && first.worldAnchor[0] == 0.0f &&
        first.constants.actorSkinLight[1] == fONE && first.constants.actorSkinLight[3] == 256 &&
        first.constants.actorOrigin[0] == 1 && first.constants.actorOrigin[2] == 3,
        "first actor snapshot changed after same-resource update");
    Require(second.worldAnchor[0] == 4.0f && second.palette != firstPalette &&
        second.palette.size() == firstPalette.size() && second.palette[0] != firstPalette[0] &&
        second.constants.actorSkinLight[0] == fONE && second.constants.actorSkinLight[3] == 128,
        "second actor capture did not retain updated pose and lighting");
    const auto vertexBuffer = first.skinnedGeometry->vertexBuffer;
    resource.Shutdown();
    Require(frames.Get(0).skinnedGeometry && frames.Get(0).skinnedGeometry->vertexBuffer == vertexBuffer &&
        vertexBuffer, "actor snapshot did not retain skinned GPU geometry after shutdown");
    frames.Clear();
    Require(frames.Size() == 0, "actor frame clear retained snapshots");
}

void Run(Priston::Platform::NativeWindowHandle window)
{
    Priston::Render::ModernRenderBackend backend;
    Require(backend.Initialize(window, 32, 32, false), "backend initialization failed");
    TestStageCapture(backend);
    TestActorCapture(backend);
    backend.Shutdown();
}
}

int main()
{
    return RunRenderTest(L"World frame resources", 32, 32, Run);
}
