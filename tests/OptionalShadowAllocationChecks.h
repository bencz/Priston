#pragma once

#include "render/scene/RenderSystem.h"
#include <stdexcept>

inline void CheckOptionalShadowAllocation(Priston::Platform::NativeWindowHandle window)
{
    using namespace Priston::Render;
    const auto require = [](bool condition, const char* message)
    { if(!condition) throw std::runtime_error(message); };
    ModernRenderSystem system;
    require(system.Initialize(window, 128, 128, false), "optional-target system failed");
    require(system.ShadowTargetTexels() == 0, "UI initialization allocated shadow maps");
    const float clear[]{0,0,0,1};
    require(system.BeginFrame(128, 128, clear), "optional-target frame failed");
    DirectionalShadowFrame sun{};
    system.SetDirectionalShadowFrame(&sun);
    POINT3D focus{};
    system.SetPointShadowFocus(&focus);
    ModernStageResources empty;
    StageShaderConstants constants{};
    for(unsigned i = 0; i < 4; ++i) constants.worldViewProjection[i * 5] = 1;
    FramePointLights lights{};
    lights.count = 1;
    // Must exceed the authored shadow near plane.
    lights.lights[0].positionRange[3] = Priston::Render::kPointShadowNearPlane + 4;
    lights.lights[0].color[0] = 255;
    system.DrawMesh(empty, constants, lights, 0, true);
    require(system.ShadowTargetTexels() == 0, "effect light allocated an authored-light shadow atlas");
    sun.enabled = true; sun.strength = 0.5f;
    const auto quality = [](ShadowQuality value) {
        auto settings = CurrentGraphicsSettings();
        settings.shadowQuality = value;
        SetGraphicsSettings(settings);
    };
    const auto texels = [](ShadowQuality value) {
        std::uint64_t total = 0;
        for(const int resolution : ModernRenderSystem::DirectionalShadowResolution(value))
            total += static_cast<std::uint64_t>(resolution) * static_cast<std::uint64_t>(resolution);
        return total;
    };
    const auto initialQuality = CurrentGraphicsSettings().shadowQuality;
    quality(ShadowQuality::Low);
    system.SetDirectionalShadowFrame(&sun);
    require(system.ShadowTargetTexels() == texels(ShadowQuality::Low) && system.DirectionalShadowsActive(),
        "first enabled sun did not allocate maps of its quality");
    // The maps follow the shadow quality, and the larger quality draws more texels.
    quality(ShadowQuality::Ultra);
    system.SetDirectionalShadowFrame(&sun);
    require(system.ShadowTargetTexels() == texels(ShadowQuality::Ultra) &&
        texels(ShadowQuality::Ultra) > texels(ShadowQuality::High) &&
        texels(ShadowQuality::High) > texels(ShadowQuality::Low), "a shadow quality change did not size the maps");
    quality(ShadowQuality::High);
    system.SetDirectionalShadowFrame(&sun);
    require(system.ShadowTargetTexels() == texels(ShadowQuality::High) && !system.DirectionalShadowsReady(),
        "resized maps kept the cascades of the earlier maps");
    quality(initialQuality);
    system.SetDirectionalShadowFrame(&sun);
    const auto directionalTexels = system.ShadowTargetTexels();
    require(directionalTexels == texels(initialQuality) && system.DirectionalShadowsActive(),
        "enabled sun did not keep maps of its quality");
    sun.enabled = false;
    system.SetDirectionalShadowFrame(&sun);
    require(system.ShadowTargetTexels() == directionalTexels && !system.DirectionalShadowsActive(),
        "temporary disable discarded allocated maps or kept collection active");
    lights.lights[0].castsShadow = true;
    system.DrawMesh(empty, constants, lights, 0, true);
    require(system.ShadowTargetTexels() > directionalTexels, "eligible lamp did not allocate local atlas");
    system.CompleteWorld();
    require(system.EndFrame(128, 128), "optional-target frame did not present");
    system.Shutdown();
    require(system.ShadowTargetTexels() == 0, "shutdown retained shadow allocations");
}
