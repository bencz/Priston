#include "RenderTestMain.h"
#include "core/AngleTables.h"
#include "core/CpuFeatures.h"
#include "render/backends/BackendTypes.h"

#include <cmath>
#include <stdexcept>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int)
{
    return nullptr;
}
DWORD GetSpeedSum(char *)
{
    return 0;
}
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage()
{
    return 0;
}
#endif

namespace
{
void Require(bool value, const char *message)
{
    if (!value)
        throw std::runtime_error(message);
}
void CheckAttachment(Priston::Render::ModernRenderBackend &backend)
{
    using namespace Priston::Render;
    smLib3d::Asset asset;
    asset.meshes.resize(1);
    asset.meshes[0].positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    asset.meshes[0].indices = {0, 1, 2};
    asset.meshes[0].primitives = {{0, 3, smLib3d::NoIndex}};
    auto model = std::make_shared<const smLib3d::Model>(std::move(asset));
    ActorFrameMesh mesh;
    mesh.InitializeAsset(model, {});
    smLib3d::Pose pose(model);
    smLib3d::Matrix hand;
    hand(0, 3) = 10; hand(1, 3) = 20; hand(2, 3) = 30;
    const POINT3D light{0, fONE, 0};
    ModernActorResources resource;
    auto update = [&] {
        pose.SetRootTransform(hand); // The caller supplies the evaluated hand transform.
        Require(resource.UpdateAsset(backend.Device(), backend.Context(), mesh, pose, light, 1, 0, nullptr),
                "Attachment update failed");
        Require(resource.IsSkinned() && resource.PaletteData(), "Missing attachment palette");
        return resource.PaletteData()[12];
    };
    const float initial = update();
    hand(0, 3) += 17;
    Require(std::abs(update() - initial - 17.f) < 0.001f,
            "Manual hand transform stayed cached at the same character position");
    hand(0, 3) -= 23;
    Require(std::abs(update() - initial + 6.f) < 0.001f, "Shared attachment retained the previous actor's transform");
}
} // namespace

int main()
{
    Priston::InitializeCpuFeatures();
    initSinCos();
    return RunRenderTest(L"Attachment regression", 32, 32, [](Priston::Platform::NativeWindowHandle window)
    {
        Priston::Render::ModernRenderBackend backend;
        Require(backend.Initialize(window, 32, 32, false), "Backend initialization failed");
        CheckAttachment(backend);
        backend.Shutdown();
    });
}
