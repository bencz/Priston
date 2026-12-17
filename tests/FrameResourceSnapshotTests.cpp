#include "render/backends/BackendTypes.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/ShadowFrameResources.h"
#include "RenderTestMain.h"

#include <algorithm>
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
using namespace Priston::Render;

void Require(bool condition, const char *message)
{
    if(!condition)
        throw std::runtime_error(message);
}

std::filesystem::path WriteFixtureBitmap()
{
    // Keep the relative fixture name inside the frozen 64-byte asset field.
    const std::filesystem::path path = "pt-snapshot-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".bmp";
    const std::array<unsigned char, 70> bmp = {
        'B','M',70,0,0,0,0,0,0,0,54,0,0,0,40,0,0,0,2,0,0,0,2,0,0,0,
        1,0,32,0,0,0,0,0,16,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,255,255,0,255,0,255,255,255,255,0,0,255,255,255};
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(bmp.data()), bmp.size());
    Require(static_cast<bool>(file), "fixture bitmap write failed");
    return path;
}

StageMesh MakeStageMesh()
{
    std::vector<WorldVertex> vertices(3);
    vertices[1].x = 1.0f;
    vertices[2].y = 1.0f;
    std::vector<unsigned int> indices{0, 1, 2};
    std::vector<MeshBatch> batches;
    StageMesh mesh;
    Require(mesh.SetData(vertices, indices, batches), "stage mesh fixture failed");
    return mesh;
}

void TestTexturePins(ModernRenderBackend &backend)
{
    const auto path = WriteFixtureBitmap();
    TextureReference legacy = {};
    std::strncpy(legacy.Name, path.string().c_str(), sizeof(legacy.Name) - 1);
    ModernTextureCache cache;
    Require(cache.ResidentBytes() == 0, "empty cache size incorrect");
    // A 2x2 RGBA8 texture and its 1x1 mip.
    const std::size_t chainBytes = ModernTextureCache::RgbaChainBytes(2, 2);
    const int owner = 1;
    const auto first = cache.Load(backend.Device(), backend.Context(), &legacy, &owner);
    Require(first != nullptr, "texture cache load failed");
    for(int i = 0; i < 1000; ++i)
        Require(cache.ResidentBytes() == chainBytes, "resident mip total incorrect");
    const int sharedOwner = 3;
    Require(cache.Load(backend.Device(), backend.Context(), &legacy, &sharedOwner) == first, "cache hit failed");
    cache.ReleaseOwner(&sharedOwner);
    Require(cache.ResidentBytes() == chainBytes, "shared lease changed resident bytes");
    auto firstPin = cache.Pin(first);
    Require(firstPin && firstPin->view == first, "texture pin failed");
    const std::weak_ptr<const ModernTextureResource> firstResource = firstPin;
    cache.ReleaseOwner(&owner);
    Require(cache.ResidentBytes() == 0, "eviction did not update resident bytes");
    Require(!firstResource.expired() && firstPin->view == first, "owner eviction destroyed pinned texture");
    const int secondOwner = 2;
    const auto second = cache.Load(backend.Device(), backend.Context(), &legacy, &secondOwner);
    Require(second != nullptr && second != first, "pinned texture handle was reused");
    Require(cache.ResidentBytes() == chainBytes, "reload did not update resident bytes");
    const std::weak_ptr<const ModernTextureResource> secondResource = cache.Pin(second);
    Require(!secondResource.expired(), "reloaded texture has no pin");
    cache.Clear();
    Require(!firstResource.expired(), "clear destroyed pinned texture");
    Require(cache.ResidentBytes() == 0, "clear did not reset resident bytes");
    firstPin.reset();
    Require(firstResource.expired(), "last pin did not destroy old texture");
    Require(secondResource.expired(), "clear did not destroy unpinned texture");
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

void TestMeshSnapshot(ModernRenderBackend &backend)
{
    StageMesh stageMesh = MakeStageMesh();
    ModernMesh source;
    Require(source.Upload(backend.Device(), stageMesh), "source mesh upload failed");
    auto snapshot = source.CaptureSnapshot();
    Require(snapshot && !snapshot->Empty() && snapshot->VertexBuffer() == source.VertexBuffer(),
        "mesh snapshot failed");
    // Snapshots of one generation share one replay copy of the batches, without legacy material pointers; a new
    // generation makes a new copy and earlier snapshots keep theirs.
    auto second = source.CaptureSnapshot();
    Require(second && &snapshot->Batches() == &second->Batches() && &snapshot->Batches() != &source.Batches() &&
        snapshot->Batches().size() == source.Batches().size(), "a generation's snapshots copied their batches");
    for(const auto &batch : snapshot->Batches())
        Require(batch.legacyMaterial == nullptr, "a replay batch kept its legacy material");
    Require(source.ReplaceIndices(backend.Device(), stageMesh), "source mesh index replacement failed");
    auto third = source.CaptureSnapshot();
    Require(third && &third->Batches() != &snapshot->Batches() && snapshot->Batches().size() == stageMesh.Batches().size(),
        "a new generation's snapshot shared the earlier copy or the earlier copy changed");
    second.reset();
    third.reset();
    const auto vertexBuffer = snapshot->VertexBuffer();
    const auto indexBuffer = snapshot->IndexBuffer();
    source.Shutdown();
    Require(source.Empty() && !snapshot->Empty() && snapshot->VertexBuffer() == vertexBuffer &&
        snapshot->IndexBuffer() == indexBuffer && snapshot->IndexCount() == 3,
        "source shutdown destroyed snapshot buffers");
    snapshot.reset();
}

void TestShadowFrameResourceLifetime(ModernRenderBackend &backend)
{
    const auto path = WriteFixtureBitmap();
    auto legacyTexture = std::make_unique<TextureReference>();
    std::strncpy(legacyTexture->Name, path.string().c_str(), sizeof(legacyTexture->Name) - 1);
    auto material = std::make_unique<EffectMaterial>();
    material->TextureCounter = 1;
    material->smTexture[0] = legacyTexture.get();
    std::vector<WorldVertex> vertices(3);
    vertices[1].x = 0.8f;
    vertices[2].y = 0.8f;
    for(auto &vertex : vertices) vertex.z = 0.5f;
    std::vector<unsigned int> indices{0, 1, 2};
    std::vector<MeshBatch> batches(1);
    batches[0].indexCount = 3;
    batches[0].legacyMaterial = material.get();
    batches[0].descriptor.textureCount = 1;
    batches[0].descriptor.writesDepth = true;
    StageMesh mesh;
    Require(mesh.SetData(vertices, indices, batches), "shadow stage fixture failed");

    ModernTextureCache cache;
    ModernStageResources resource;
    Require(resource.Upload(backend.Device(), backend.Context(), mesh, &cache), "shadow resource upload failed");
    Require(resource.UpdateTextures(backend.Device(), backend.Context(), &cache, 0), "shadow texture upload failed");
    ShadowFrameResources pool;
    const std::size_t slot = pool.Capture(resource, cache, 0);
    const ShadowFrameResources::Snapshot &snapshot = pool.Get(slot);
    Require(!snapshot.mesh.Empty() && !snapshot.batches.empty(), "shadow snapshot mesh missing");
    Require(!snapshot.texturePins.empty() && snapshot.textures[0].stages[0] != nullptr,
        "shadow snapshot did not pin base texture");
    const auto texture = snapshot.textures[0].stages[0];
    const auto vertexBuffer = snapshot.mesh.VertexBuffer();
    std::weak_ptr<const ModernTextureResource> texturePin;
    for(const auto &pin : snapshot.texturePins)
        if(pin && pin->view == texture) texturePin = pin;
    Require(!texturePin.expired(), "shadow snapshot pin does not own its base texture");
    resource.Shutdown();
    cache.Clear();
    material.reset();
    legacyTexture.reset();
    mesh.Clear();
    Require(snapshot.batches[0].geometry.legacyMaterial == nullptr &&
        snapshot.mesh.Batches()[0].legacyMaterial == nullptr,
        "shadow snapshot kept a legacy material pointer");
    Require(!texturePin.expired() && snapshot.textures[0].stages[0] == texture &&
        snapshot.mesh.VertexBuffer() == vertexBuffer,
        "shadow snapshot retained game/cache-owned resources instead of pins");

    ModernStageRenderer renderer;
    ModernShadowMap shadow;
    Require(renderer.Initialize(backend.Device()) && shadow.Initialize(backend.Device(), 32),
        "shadow fixture initialization failed");
    StageShaderConstants constants{};
    for(int axis = 0; axis < 4; ++axis) constants.worldViewProjection[axis * 5] = 1.0f;
    Require(backend.BeginFrame(), "shadow fixture frame failed");
    shadow.BeginCascade(backend.Context(), 0);
    renderer.BeginShadowPass(*backend.Context());
    renderer.DrawShadow(backend.Context(), snapshot.mesh, constants, snapshot.batches, &snapshot.textures);
    renderer.EndShadowPass(backend.Context());
    shadow.EndCascades(backend.Context());
    std::vector<float> depth;
    int size = 0;
    Require(shadow.ReadDepth(backend.Context(), 0, depth, size) && size == shadow.Resolution(), "shadow depth readback failed");
    Require(*std::min_element(depth.begin(), depth.end()) < 0.99f,
        "snapshot did not render after source destruction");
    Require(backend.EndFrame(), "shadow fixture presentation failed");
    Require(backend.Device()->ValidationErrors() == 0, "shadow replay emitted Vulkan validation errors");
    shadow.Shutdown();
    renderer.Shutdown();
    pool.Clear();
    Require(texturePin.expired(), "shadow pool clear did not release captured GPU resources");
    mesh = MakeStageMesh();
    Require(resource.Upload(backend.Device(), backend.Context(), mesh, &cache), "shadow resource reupload failed");
    Require(pool.Capture(resource, cache, 0) == 0, "shadow pool did not reuse cleared slot");
    pool.Clear();
    resource.Shutdown();
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

void Run(Priston::Platform::NativeWindowHandle window)
{
    ModernRenderBackend backend;
    Require(backend.Initialize(window, 32, 32, false), "backend initialization failed");
    TestTexturePins(backend);
    TestMeshSnapshot(backend);
    TestShadowFrameResourceLifetime(backend);
    backend.Shutdown();
}
} // namespace

int main()
{
    return RunRenderTest(L"Frame resource snapshots", 32, 32, Run);
}
