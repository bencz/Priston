#include "render/scene/RenderSystem.h"
#include "render/resources/CaptureImage.h"
#include "RenderTestMain.h"
#include "render/scene/RenderMath.h"
#include "render/shared/HdrComposition.h"
#include "RenderEvidence.h"
#include "render/settings/GraphicsSettings.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("Volumetric test reached legacy collision"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("Volumetric test reached legacy asset cache"); }
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { throw std::runtime_error("Volumetric test reached legacy message pump"); }
#endif

namespace
{
using namespace Priston::Render;
constexpr int kSize = 96;

void Require(bool condition, const std::string &message)
{
    if(!condition) throw std::runtime_error(message);
}

// A floor near the camera (the middle rows see only air) and, optionally, a
// double-sided roof 130 units above the eye covering the world's -x half ahead
// of the camera: the low sun ahead casts its shadow over all the air beneath
// the roof, and none over +x. The wall, a double-sided plane x = -30 from 300
// to 550 units ahead, stands left of a lamp 400 units ahead, nearly edge-on
// to the camera.
StageMesh MakeScene(bool roof, bool wall = false)
{
    std::vector<WorldVertex> vertices;
    std::vector<unsigned int> indices;
    const auto quad = [&](float x0, float x1, float z1, float y, short light)
    {
        const auto first = static_cast<unsigned int>(vertices.size());
        for(const auto &corner : std::array<std::array<float, 2>, 4>{{{{x0, -400.0f}}, {{x1, -400.0f}},
            {{x0, z1}}, {{x1, z1}}}})
        {
            WorldVertex vertex{};
            vertex.x = corner[0]; vertex.y = y; vertex.z = corner[1];
            vertex.ny = 1.0f;
            vertex.light[0] = vertex.light[1] = vertex.light[2] = light;
            vertex.light[3] = 255;
            vertices.push_back(vertex);
        }
        for(unsigned int offset : {0u, 1u, 2u, 2u, 1u, 3u, 0u, 2u, 1u, 1u, 2u, 3u})
            indices.push_back(first + offset);
    };
    quad(-3000.0f, 3000.0f, 300.0f, 0.0f, 120);
    if(roof) quad(-3000.0f, 0.0f, 4000.0f, 150.0f, 60);
    if(wall)
    {
        const auto first = static_cast<unsigned int>(vertices.size());
        for(const auto &corner : std::array<std::array<float, 2>, 4>{{{{300.0f, 0.0f}}, {{550.0f, 0.0f}},
            {{300.0f, 300.0f}}, {{550.0f, 300.0f}}}})
        {
            WorldVertex vertex{};
            vertex.x = -30.0f; vertex.y = corner[1]; vertex.z = corner[0];
            vertex.nx = 1.0f;
            vertex.light[0] = vertex.light[1] = vertex.light[2] = 60;
            vertex.light[3] = 255;
            vertices.push_back(vertex);
        }
        for(unsigned int offset : {0u, 1u, 2u, 2u, 1u, 3u, 0u, 2u, 1u, 1u, 2u, 3u})
            indices.push_back(first + offset);
    }
    StageMesh mesh;
    std::vector<MeshBatch> batches;
    Require(mesh.SetData(vertices, indices, batches), "Scene creation failed");
    return mesh;
}

struct Columns
{
    double left = 0.0, right = 0.0;
};

void Run(Priston::Platform::NativeWindowHandle window)
{
    ModernRenderSystem renderer;
    Require(renderer.Initialize(window, kSize, kSize, false, 1), "Renderer initialization failed");
    const auto roofMesh = MakeScene(true), openMesh = MakeScene(false), wallMesh = MakeScene(false, true);
    ModernStageResources roof, open;
    Require(renderer.UploadStageResources(roof, roofMesh) && renderer.UploadStageResources(open, openMesh),
        "Scene upload failed");
    // Lamps cast the shadows of animated models only: the wall is one, with a
    // white base image (classic casters need one).
    const auto texturePath = std::filesystem::temp_directory_path() /
        ("pt-wall-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count() % 1000000) + ".bmp");
    struct Cleanup
    {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{texturePath};
    Require(Priston::Render::Capture::Save(texturePath.string(), 2, 2, std::vector<std::uint8_t>(2 * 8, 255), false),
        "Wall texture write failed");
    TextureReference texture{};
    std::strncpy(texture.Name, texturePath.string().c_str(), sizeof(texture.Name) - 1);
    EffectMaterial material{};
    material.TextureCounter = 1;
    material.smTexture[0] = &texture;
    ActorFrameMesh wallFrame;
    ModernActorResources wallModel;
    {
        auto vertices = wallMesh.Vertices();
        std::vector<unsigned int> indices(wallMesh.Indices().begin() + 12, wallMesh.Indices().end());
        std::vector<MeshBatch> batches(1);
        batches[0].legacyMaterial = &material;
        batches[0].descriptor.textureCount = 1;
        batches[0].descriptor.cullMode = CullMode::None;
        batches[0].indexCount = static_cast<unsigned int>(indices.size());
        Require(wallFrame.SetData(vertices, indices, batches) && renderer.UpdateDeformedResources(wallModel, wallFrame, 0),
            "Wall model upload failed");
    }
    const ModernActorResources *model = nullptr;
    const float length = std::sqrt(0.42f * 0.42f + 0.9f * 0.9f);
    const float toSun[3] = {0.0f, 0.42f / length, 0.9f / length};
    // Horizontal rays from 20 units above the ground through the screen's
    // middle rows, a quarter of the width either side of the centre.
    HdrCompositionSettings composition;
    const auto frame = [&](const ModernStageResources &scene, bool sunlit, bool worldView,
        const FramePointLights &lights = {}, bool outdoor = true, const POINT3D *lampFocus = nullptr)
    {
        const float black[4] = {0, 0, 0, 1};
        Require(renderer.BeginFrame(kSize, kSize, black), "Frame begin failed");
        EnvironmentLightingFrame environment{};
        environment.enabled = outdoor;
        for(int channel = 0; channel < 3; ++channel)
        {
            environment.ambient[channel] = 0.6f;
            environment.sunlight[channel] = sunlit ? 0.5f : 0.0f;
            environment.toSun[channel] = toSun[channel];
        }
        renderer.SetEnvironmentLightingFrame(&environment);
        DirectionalShadowFrame sun{};
        sun.enabled = outdoor;
        sun.strength = 0.7f;
        std::copy_n(toSun, 3, sun.lightDirection);
        sun.focus = POINT3D{0, 0, 500 * fONE};
        renderer.SetDirectionalShadowFrame(&sun);
        renderer.SetPointShadowFocus(lampFocus);
        StageShaderConstants constants{};
        const POINT3D camera{0, 20 * fONE, 0};
        const POINT3D target{0, 20 * fONE, 500 * fONE};
        BuildWorldViewProjection(constants.worldViewProjection, camera, target, kSize, kSize, 0.9f, 20.0f, kSceneFarPlane);
        constants.cameraPosition[1] = 20.0f;
        renderer.DrawMesh(scene, constants, lights, 0, true);
        if(model)
        {
            const float anchor[3] = {};
            renderer.DrawMesh(*model, constants, lights, anchor, 0, true);
        }
        if(worldView) renderer.RequestWorldViewEffects();
        renderer.CompleteWorld();
        renderer.SetHdrComposition(composition);
        renderer.CaptureNextComposition();
        Require(renderer.EndFrame(kSize, kSize), "Frame end failed");
        std::vector<unsigned char> rgba;
        int width = 0, height = 0;
        Require(renderer.CapturedComposition(rgba, width, height) && width == kSize && height == kSize,
            "Composition capture failed");
        return rgba;
    };
    const auto columns = [](const std::vector<unsigned char> &rgba)
    {
        Columns result;
        int count = 0;
        for(int y = kSize / 2 - 3; y <= kSize / 2 + 2; ++y)
            for(int x = kSize / 5; x < kSize * 3 / 10; ++x, ++count)
                for(int channel = 0; channel < 3; ++channel)
                {
                    result.left += rgba[(static_cast<std::size_t>(y) * kSize + x) * 4 + channel];
                    result.right += rgba[(static_cast<std::size_t>(y) * kSize + kSize - 1 - x) * 4 + channel];
                }
        result.left /= count * 3.0;
        result.right /= count * 3.0;
        return result;
    };
    const auto settle = [&](const ModernStageResources &scene, bool sunlit, bool worldView,
        const FramePointLights &lights = {}, bool outdoor = true, const POINT3D *lampFocus = nullptr)
    {
        std::vector<unsigned char> rgba;
        for(int i = 0; i < 16; ++i) rgba = frame(scene, sunlit, worldView, lights, outdoor, lampFocus);
        return rgba;
    };

    const auto plain = settle(open, true, false);
    const auto clear = settle(open, true, true);
    const auto shafts = settle(roof, true, true);
    const auto night = settle(roof, false, true);
    SaveRenderEvidence(clear, kSize, kSize, "volumetric-clear");
    SaveRenderEvidence(shafts, kSize, kSize, "volumetric-shafts");
    const auto plainColumns = columns(plain), clearColumns = columns(clear);
    const auto shaftColumns = columns(shafts), nightColumns = columns(night);
    std::printf("Volumetric light: plain %.1f/%.1f, clear %.1f/%.1f, roof %.1f/%.1f, night %.1f/%.1f\n",
        plainColumns.left, plainColumns.right, clearColumns.left, clearColumns.right, shaftColumns.left,
        shaftColumns.right, nightColumns.left, nightColumns.right);

    Require(plainColumns.left < 4.0 && plainColumns.right < 4.0, "The empty sky is not black without world-view effects");
    Require(clearColumns.left > 6.0 && clearColumns.right > 6.0, "Sunlit air scattered no light toward the camera");
    Require(std::fabs(clearColumns.left - clearColumns.right) < 0.1 * clearColumns.left,
        "Unshadowed air scattered unevenly");
    const double lit = std::max(shaftColumns.left, shaftColumns.right);
    const double shadowed = std::min(shaftColumns.left, shaftColumns.right);
    Require(lit > 6.0 && shadowed < 0.3 * lit, "Air in the roof's shadow scattered sunlight");
    Require(nightColumns.left < 4.0 && nightColumns.right < 4.0, "Air scattered light without sunlight");

    // Without temporal antialiasing (and the lens's grain) the froxels'
    // per-frame jitter is accumulated: consecutive frames differ by at most the
    // rounding of one display level, nowhere visibly.
    auto graphics = Priston::Render::CurrentGraphicsSettings();
    graphics.antiAliasing = Priston::Render::AntiAliasing::Off;
    graphics.lensEffects = false;
    Priston::Render::SetGraphicsSettings(graphics);
    const auto settled = settle(roof, true, true);
    const auto next = frame(roof, true, true);
    graphics = {};
    Priston::Render::SetGraphicsSettings(graphics);
    double flicker = 0.0, roughness = 0.0;
    int samples = 0, largest = 0;
    for(int y = kSize / 2 - 20; y < kSize / 2 + 20; ++y)
        for(int x = kSize / 5; x < kSize * 4 / 5; ++x, ++samples)
        {
            const auto offset = (static_cast<std::size_t>(y) * kSize + x) * 4 + 1;
            const int change = std::abs(int(next[offset]) - int(settled[offset]));
            flicker += change;
            largest = std::max(largest, change);
            roughness += std::abs(int(next[offset + 4]) - int(next[offset]));
        }
    flicker /= samples;
    roughness /= samples;
    std::printf("Accumulated scattering without TAA: flicker %.2f (largest %d), neighbour difference %.2f\n", flicker,
        largest, roughness);
    Require(largest <= 1 && flicker < 0.15, "The in-scattering flickers between frames without temporal antialiasing");

    // Indoors and at night lamps scatter in the air around them: an authored
    // lamp ahead and to the left lights the air of the left columns' rays
    // only. Effect lights (no authored lamp) have no halo.
    FramePointLights lamps{};
    lamps.count = 1;
    lamps.lights[0].positionRange[0] = -97.0f;
    lamps.lights[0].positionRange[1] = 20.0f;
    lamps.lights[0].positionRange[2] = 400.0f;
    lamps.lights[0].positionRange[3] = 200.0f;
    lamps.lights[0].color[0] = lamps.lights[0].color[1] = lamps.lights[0].color[2] = 255.0f;
    lamps.lights[0].castsShadow = true;
    const auto halo = columns(settle(open, false, true, lamps, false));
    auto effect = lamps;
    effect.lights[0].castsShadow = false;
    const auto unlit = columns(settle(open, false, true, effect, false));
    // The same lamp in candela-derived units: its falloff peaks near the lamp.
    auto photometric = lamps;
    photometric.lights[0].photometric = true;
    photometric.lights[0].sourceRadius = 5.0f;
    photometric.lights[0].color[0] = photometric.lights[0].color[1] = photometric.lights[0].color[2] = 255.0f * 400.0f;
    const auto bulb = columns(settle(open, false, true, photometric, false));
    auto photometricEffect = photometric;
    photometricEffect.lights[0].castsShadow = false;
    const auto bulbUnlit = columns(settle(open, false, true, photometricEffect, false));
    std::printf("Lamp halos: classic %.1f/%.1f, effect %.1f/%.1f, photometric %.1f/%.1f, effect %.1f/%.1f\n",
        halo.left, halo.right, unlit.left, unlit.right, bulb.left, bulb.right, bulbUnlit.left, bulbUnlit.right);
    // The same light as an effect light lights the floor alike (and the lens
    // scatters that light): the difference is the authored lamp's halo. The
    // right columns' inner rays pass within the range's edge, and the froxel
    // tiles soften the halo's edge by a tile.
    Require(halo.left - unlit.left > 10.0 && std::fabs(halo.right - unlit.right) < 6.0,
        "An authored lamp lit no air around it, or an effect light did");
    Require(bulb.left - bulbUnlit.left > 10.0 && std::fabs(bulb.right - bulbUnlit.right) < 6.0,
        "A photometric lamp lit no air around it");
    // A lamp switched off leaves no glow in the air the next frame: the history is clamped to the froxel and its six
    // face neighbours of this frame.
    settle(open, false, true, lamps, false);
    const auto switchedOff = columns(frame(open, false, true, effect, false));
    std::printf("Lamp switched off: %.1f the next frame, %.1f settled unlit\n", switchedOff.left, unlit.left);
    Require(switchedOff.left - unlit.left < 0.1 * (halo.left - unlit.left), "A lamp switched off left its glow in the air");

    // A lamp with a point-shadow map casts shadows into its air: the wall left
    // of the lamp shadows the air behind it that the left columns' rays cross,
    // while without the wall both sides take the lamp's light alike.
    FramePointLights shadowing{};
    shadowing.count = 1;
    shadowing.lights[0].positionRange[0] = 0.0f;
    shadowing.lights[0].positionRange[1] = 20.0f;
    shadowing.lights[0].positionRange[2] = 400.0f;
    shadowing.lights[0].positionRange[3] = 250.0f;
    shadowing.lights[0].color[0] = shadowing.lights[0].color[1] = shadowing.lights[0].color[2] = 255.0f;
    shadowing.lights[0].castsShadow = true;
    const POINT3D lampFocus{0, 0, 400 * fONE};
    // The first frames render the lamp's shadow faces; the air is measured
    // once they are resident.
    settle(open, false, true, shadowing, false, &lampFocus);
    const auto unwalled = columns(settle(open, false, true, shadowing, false, &lampFocus));
    model = &wallModel;
    settle(open, false, true, shadowing, false, &lampFocus);
    const auto walledImage = settle(open, false, true, shadowing, false, &lampFocus);
    model = nullptr;
    SaveRenderEvidence(walledImage, kSize, kSize, "volumetric-lamp-shadow");
    const auto walled = columns(walledImage);
    std::printf("Lamp shadow: open %.1f/%.1f, walled %.1f/%.1f\n", unwalled.left, unwalled.right, walled.left,
        walled.right);
    Require(unwalled.left > 15.0 && std::fabs(unwalled.left - unwalled.right) < 0.15 * unwalled.left,
        "Air around a shadowing lamp scattered unevenly without an occluder");
    Require(walled.right > 0.8 * unwalled.right && walled.left < 0.6 * walled.right,
        "The wall cast no shadow into the lamp's air");

    // The lens scatters a share of all light: the black air just above the
    // lit floor takes a glow that a lens without scatter does not give it.
    const auto band = [&](const std::vector<unsigned char> &rgba) {
        double sum = 0.0;
        // The horizon rows either side of the centre, whichever way up.
        for(int y = kSize / 2 - 6; y < kSize / 2 + 6; ++y)
            for(int x = kSize / 4; x < kSize * 3 / 4; ++x)
                sum += rgba[(static_cast<std::size_t>(y) * kSize + x) * 4 + 1];
        return sum / (12.0 * kSize / 2);
    };
    const auto scattered = settle(open, false, false, lamps, false);
    composition.lensScatter = 0.0f;
    const auto clean = settle(open, false, false, lamps, false);
    composition = {};
    SaveRenderEvidence(scattered, kSize, kSize, "lens-scatter");
    std::printf("Lens scatter: air above the floor %.2f with, %.2f without\n", band(scattered), band(clean));
    Require(band(scattered) > band(clean) + 0.5, "The lens scattered no light");
    wallModel.Shutdown();
    renderer.Shutdown();
}
} // namespace

int main(int argc, char **argv)
{
	TakeRenderEvidenceArgument(argc, argv);
    return RunRenderTest(L"Volumetric light", kSize, kSize, Run);
}
