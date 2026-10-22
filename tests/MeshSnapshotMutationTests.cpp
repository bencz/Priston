#include "render/backends/BackendTypes.h"
#include "render/scene/RenderMesh.h"
#include "RenderTestMain.h"

#include <cstdio>
#include <set>
#include <stdexcept>
#include <vector>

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

ActorFrameMesh MakeFrame(unsigned int vertexCount, float marker)
{
    std::vector<WorldVertex> vertices(vertexCount);
    for(unsigned int index = 0; index < vertexCount; ++index)
    {
        vertices[index].x = marker + static_cast<float>(index);
        vertices[index].y = marker * 2.0f;
        vertices[index].z = -marker;
        vertices[index].nx = 0.0f;
        vertices[index].ny = 1.0f;
        vertices[index].nz = 0.0f;
    }
    std::vector<unsigned int> indices;
    for(unsigned int index = 0; index + 2 < vertexCount; index += 3)
    {
        indices.push_back(index);
        indices.push_back(index + 1);
        indices.push_back(index + 2);
    }
    std::vector<MeshBatch> batches(1);
    batches[0].firstIndex = 0;
    batches[0].indexCount = static_cast<unsigned int>(indices.size());
    ActorFrameMesh frame;
    Require(frame.SetData(vertices, indices, batches), "frame fixture creation failed");
    return frame;
}

// Every update writes a generation no submission or snapshot still reads; a
// captured snapshot keeps its own until released.
void TestSnapshotMutation(ModernRenderBackend &backend)
{
    auto *device = backend.Device();
    auto *context = backend.Context();
    // The game updates a mesh once per presented frame.
    const auto present = [&]
    {
        Require(backend.BeginFrame(), "frame failed");
        backend.Clear(0, 0, 0, 1);
        Require(backend.EndFrame(), "presentation failed");
    };
    ModernMesh mesh;
    const ActorFrameMesh large = MakeFrame(12, 10.0f);
    const ActorFrameMesh small = MakeFrame(6, 20.0f);
    const ActorFrameMesh deformed = MakeFrame(6, 30.0f);
    const ActorFrameMesh dynamicUpdate = MakeFrame(6, 40.0f);
    Require(mesh.UpdateDynamic(device, context, large), "initial dynamic upload failed");
    Require(mesh.UpdateDynamic(device, context, small), "smaller dynamic upload failed");
    Require(mesh.IndexCount() == small.Indices().size(), "smaller dynamic upload kept the larger frame");

    auto snapshot = mesh.CaptureSnapshot();
    Require(snapshot && snapshot->IndexCount() == small.Indices().size(), "snapshot did not capture small frame");
    const auto pinnedVertex = snapshot->VertexBuffer();
    const auto pinnedIndex = snapshot->IndexBuffer();
    for(int update = 0; update < 8; ++update)
    {
        Require(mesh.UpdateDeformed(device, context, update % 2 ? small : deformed), "pinned deformation failed");
        Require(mesh.VertexBuffer() != pinnedVertex && mesh.IndexBuffer() != pinnedIndex,
            "pinned deformation mutated its snapshot generation");
        present();
    }
    Require(!mesh.UpdateDeformed(device, context, large), "deformation changed the frame topology");
    Require(snapshot->VertexBuffer() == pinnedVertex && snapshot->IndexBuffer() == pinnedIndex &&
        snapshot->IndexCount() == small.Indices().size(), "deformation changed a captured snapshot");

    auto dynamicSnapshot = mesh.CaptureSnapshot();
    const auto dynamicPinnedVertex = dynamicSnapshot->VertexBuffer();
    for(int update = 0; update < 8; ++update)
    {
        Require(mesh.UpdateDynamic(device, context, update % 2 ? small : dynamicUpdate), "pinned dynamic update failed");
        Require(mesh.VertexBuffer() != dynamicPinnedVertex && mesh.VertexBuffer() != pinnedVertex,
            "pinned dynamic update mutated its snapshot generation");
        present();
    }
    Require(dynamicSnapshot->VertexBuffer() == dynamicPinnedVertex && snapshot->VertexBuffer() == pinnedVertex,
        "dynamic updates changed a captured snapshot");

    snapshot.reset();
    dynamicSnapshot.reset();
    // Unpinned updates cycle through a bounded set of completed generations.
    std::set<decltype(mesh.VertexBuffer())> generations;
    for(int update = 0; update < 32; ++update)
    {
        Require(mesh.UpdateDynamic(device, context, update % 2 ? small : dynamicUpdate),
            "unpinned dynamic update failed");
        generations.insert(mesh.VertexBuffer());
        present();
    }
    Require(generations.size() <= Vulkan::kFramesInFlight + 3, "unpinned dynamic update did not reuse capacity");
    mesh.Shutdown();
}

void Run(Priston::Platform::NativeWindowHandle window)
{
    ModernRenderBackend backend;
    Require(backend.Initialize(window, 32, 32, false), "backend initialization failed");
    TestSnapshotMutation(backend);
    backend.Shutdown();
}
} // namespace

int main()
{
    return RunRenderTest(L"Mesh snapshot mutation", 32, 32, Run);
}
