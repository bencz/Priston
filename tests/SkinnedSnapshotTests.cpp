#include "core/AngleTables.h"
#include "render/backends/BackendTypes.h"
#include "render/scene/RenderMath.h"
#include "RenderTestMain.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <vector>
#include <stdexcept>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
using namespace Priston::Render;

void Require(bool condition, const char *message)
{
    if(!condition)
        throw std::runtime_error(message);
}

std::shared_ptr<const smLib3d::Model> MakeModel()
{
    smLib3d::Asset asset;
    asset.meshes.resize(1);
    asset.meshes[0].positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    asset.meshes[0].indices = {0, 1, 2};
    asset.meshes[0].primitives = {{0, 3, smLib3d::NoIndex}};
    return std::make_shared<const smLib3d::Model>(std::move(asset));
}

void TestSkinnedGeometryOutlivesActorResource(ModernRenderBackend &backend)
{
    auto model = MakeModel();
    ActorFrameMesh mesh;
    mesh.InitializeAsset(model, {});
    smLib3d::Pose evaluated(model);
    POINT3D position = {};
    POINT3D angle = {};
    POINT3D lightDirection = {0, fONE, 0};
    ModernActorResources resource;
    Require(resource.UpdateAsset(backend.Device(), backend.Context(), mesh, evaluated, lightDirection, 1, 0, nullptr),
        "actual actor resource did not build skinned geometry");
    Require(resource.IsSkinned(), "fixture took the CPU-deformed actor path");
    auto poseRevision = resource.PoseRevision();
    Require(poseRevision != 0, "initial skinned pose has no shadow generation");
    auto snapshot = resource.CaptureSkinnedGeometry();
    Require(snapshot != nullptr && snapshot->vertexBuffer && snapshot->indexBuffer,
        "actor resource did not initialize a skinned geometry lease");
    const auto vertexBuffer = snapshot->vertexBuffer;
    const auto indexBuffer = snapshot->indexBuffer;
    const MeshBatch capturedBounds = resource.SkinnedBatches().front();
    Require(capturedBounds.hasBounds, "real actor resource did not calculate pose bounds");
    for(int pose = 0; pose < 4; ++pose)
    {
        position = {(10 + pose) * fONE, -pose * fONE, 2 * pose * fONE};
        angle.y = pose * 256;
        evaluated.SetRootTransform(BuildModelTransform(position, angle, pose + 1.0));
        Require(resource.UpdateAsset(backend.Device(), backend.Context(), mesh, evaluated, lightDirection, pose + 1.0,
            0, nullptr), "actor pose update failed");
        Require(resource.PoseRevision() != poseRevision, "changed palette retained its shadow generation");
        poseRevision = resource.PoseRevision();
        Require(resource.CaptureSkinnedGeometry() == snapshot, "pose update rebuilt static geometry");
        const auto &batch = resource.SkinnedBatches().front();
        Require(batch.hasBounds, "changed pose lost its bounds");
        const float *matrix = resource.PaletteData();
        for(int vertex = 0; vertex < 3; ++vertex)
            for(int axis = 0; axis < 3; ++axis)
            {
                float value = matrix[axis * 4 + 3];
                if(vertex == 1) value += matrix[axis * 4];
                if(vertex == 2) value += matrix[axis * 4 + 1];
                Require(value >= batch.boundsMin[axis] && value <= batch.boundsMax[axis],
                    "resource pose bounds did not follow translation/rotation/scale");
            }
    }
    Require(!std::equal(capturedBounds.boundsMin, capturedBounds.boundsMin + 3,
        resource.SkinnedBatches().front().boundsMin), "pose cache retained the original bounds");

    const std::weak_ptr<const ModernSkinnedGeometry> lease = snapshot;
    resource.Shutdown();
    Require(!lease.expired() && snapshot->vertexBuffer == vertexBuffer && snapshot->indexBuffer == indexBuffer,
        "actor shutdown destroyed captured skinned geometry");
    snapshot.reset();
    Require(lease.expired(), "releasing the final skinned snapshot lease did not delete GPU objects");
}

// Two instances of one model take turns in its resource: an instance whose pose, light and scale did not change gets
// its palette, bounds and revision back, and a pose the resource already shows builds nothing again.
void TestInstancePalettes(ModernRenderBackend &backend)
{
    auto model = MakeModel();
    ActorFrameMesh mesh;
    mesh.InitializeAsset(model, {});
    smLib3d::Pose first(model), second(model);
    first.SetRootTransform(BuildModelTransform(POINT3D{fONE, 0, 0}, POINT3D{}, 1));
    second.SetRootTransform(BuildModelTransform(POINT3D{0, 4 * fONE, 0}, POINT3D{0, 512, 0}, 2));
    const POINT3D light = {0, fONE, 0};
    ModernActorResources resource, fresh;
    ActorInstancePalette firstState, secondState;
    const auto update = [&](smLib3d::Pose &pose, ActorInstancePalette *state, const POINT3D &direction) {
        Require(resource.UpdateAsset(backend.Device(), backend.Context(), mesh, pose, direction, 1, 0, nullptr, state),
            "instance pose update failed");
    };
    const auto palette = [](const ModernActorResources &from) {
        return std::vector<float>(from.PaletteData(), from.PaletteData() + from.BoneCount() * kSkinningPaletteFloats);
    };
    update(first, &firstState, light);
    const auto firstRevision = resource.PoseRevision();
    const auto firstPalette = palette(resource);
    const MeshBatch firstBounds = resource.SkinnedBatches().front();
    update(first, &firstState, light);
    Require(resource.PoseRevision() == firstRevision, "an unchanged pose built its palette again");
    update(second, &secondState, light);
    Require(resource.PoseRevision() != firstRevision && palette(resource) != firstPalette,
        "another instance's pose did not replace the palette");
    update(first, &firstState, light);
    const auto &restored = resource.SkinnedBatches().front();
    Require(resource.PoseRevision() == firstRevision && palette(resource) == firstPalette &&
        restored.hasBounds == firstBounds.hasBounds &&
        std::equal(restored.boundsMin, restored.boundsMin + 3, firstBounds.boundsMin) &&
        std::equal(restored.boundsMax, restored.boundsMax + 3, firstBounds.boundsMax),
        "an instance did not get its palette, bounds and revision back");
    first.SetRootTransform(BuildModelTransform(POINT3D{3 * fONE, 0, 0}, POINT3D{}, 1));
    update(first, &firstState, light);
    Require(resource.PoseRevision() != firstRevision, "a moved pose kept its previous palette");
    Require(fresh.UpdateAsset(backend.Device(), backend.Context(), mesh, first, light, 1, 0, nullptr) &&
        palette(resource) == palette(fresh), "a rebuilt instance palette differs from a fresh resource's");
    const auto movedRevision = resource.PoseRevision();
    update(first, &firstState, POINT3D{fONE, 0, 0});
    Require(resource.PoseRevision() != movedRevision, "a changed light kept the previous palette");
    resource.Shutdown();
    fresh.Shutdown();
}

void Run(Priston::Platform::NativeWindowHandle window)
{
    ModernRenderBackend backend;
    Require(backend.Initialize(window, 32, 32, false), "backend initialization failed");
    TestSkinnedGeometryOutlivesActorResource(backend);
    TestInstancePalettes(backend);
    backend.Shutdown();
}
} // namespace

int main()
{
    initSinCos();
    return RunRenderTest(L"Skinned snapshot", 32, 32, Run);
}
