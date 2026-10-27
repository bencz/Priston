#include "render/scene/RenderSystem.h"
#include "presentation/PresentationSettings.h"
#include "render/resources/CaptureImage.h"
#include "RenderEvidence.h"
#include "RenderTestMain.h"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
using namespace Priston::Render;
using Pixels = std::vector<unsigned char>;
constexpr int kSize = 128;
constexpr float kViewExtent = 90.0f;

void Require(bool condition, const char *message)
{
    if(!condition) throw std::runtime_error(message);
}

void DisableScreenSpaceEffects()
{
    auto settings = Priston::Presentation::CurrentGraphicsSettings();
    settings.antiAliasing = Priston::Presentation::AntiAliasing::Off;
    settings.ambientOcclusion = settings.contactShadows = false;
    settings.screenReflections = settings.localProbes = settings.depthOfField = false;
    settings.cameraMotionBlur = false;
    settings.volumetric = Priston::Presentation::VolumetricQuality::Off;
    settings.rayTracing = false;
    Priston::Presentation::SetGraphicsSettings(settings);
}

WorldVertex Vertex(float x, float y, float z, float nx, float ny, float nz, float u, float v)
{
    WorldVertex vertex{};
    vertex.x = x;
    vertex.y = y;
    vertex.z = z;
    vertex.nx = nx;
    vertex.ny = ny;
    vertex.nz = nz;
    vertex.light[0] = vertex.light[1] = vertex.light[2] = vertex.light[3] = 255;
    vertex.uv[0][0] = u;
    vertex.uv[0][1] = v;
    return vertex;
}

StageMesh MakeMesh(std::vector<WorldVertex> vertices, std::vector<unsigned int> indices,
    const EffectMaterial &material)
{
    MeshBatch batch{};
    batch.legacyMaterial = &material;
    batch.descriptor.textureCount = 1;
    batch.descriptor.cullMode = CullMode::None;
    batch.indexCount = static_cast<unsigned int>(indices.size());
    batch.hasBounds = true;
    for(unsigned int axis = 0; axis < 3; ++axis)
    {
        batch.boundsMin[axis] = 1e9f;
        batch.boundsMax[axis] = -1e9f;
    }
    for(const auto &vertex : vertices)
    {
        const float position[3] = {vertex.x, vertex.y, vertex.z};
        for(unsigned int axis = 0; axis < 3; ++axis)
        {
            batch.boundsMin[axis] = std::min(batch.boundsMin[axis], position[axis]);
            batch.boundsMax[axis] = std::max(batch.boundsMax[axis], position[axis]);
        }
    }
    std::vector<MeshBatch> batches{batch};
    StageMesh mesh;
    Require(mesh.SetData(vertices, indices, batches), "fixture mesh creation failed");
    return mesh;
}

// A low-poly cylinder along z with smooth radial normals, as classic models
// shade their few-sided limbs and robes. Seen from above, its terminator for a
// light from +x runs along the top, where facets lean away from the light while
// their interpolated normals still face it.
constexpr float kRadius = 30.0f, kAxisHeight = 40.0f, kHalfLength = 60.0f;
StageMesh MakeCylinder(const EffectMaterial &material)
{
    constexpr int kSides = 6;
    std::vector<WorldVertex> vertices;
    std::vector<unsigned int> indices;
    for(int side = 0; side <= kSides; ++side)
    {
        const float angle = 6.28318530718f * static_cast<float>(side) / kSides;
        const float nx = std::cos(angle), ny = std::sin(angle);
        for(const float z : {-kHalfLength, kHalfLength})
            vertices.push_back(Vertex(kRadius * nx, kAxisHeight + kRadius * ny, z, nx, ny, 0.0f,
                static_cast<float>(side) / kSides, z > 0.0f ? 1.0f : 0.0f));
    }
    for(unsigned int side = 0; side < kSides; ++side)
    {
        const unsigned int a = side * 2, b = a + 1, c = a + 2, d = a + 3;
        for(const unsigned int index : {a, c, b, b, c, d})
            indices.push_back(index);
    }
    return MakeMesh(vertices, indices, material);
}

// A floor and, around a lamp at kLampHeight, the four bars of its frame
// hanging from 10 to 50 units below it, 20 units out: their lower parts lie
// beyond the shadow near plane, inside the reach of a lamp's fixture, and
// would cast wedges onto the floor in view.
constexpr float kLampHeight = 100.0f, kFrameOffset = 20.0f;
StageMesh MakeLantern(const EffectMaterial &material)
{
    std::vector<WorldVertex> vertices;
    std::vector<unsigned int> indices;
    const auto quad = [&](const std::array<std::array<float, 3>, 4> &corners) {
        const auto first = static_cast<unsigned int>(vertices.size());
        for(const auto &corner : corners)
            vertices.push_back(Vertex(corner[0], corner[1], corner[2], 0.0f, 1.0f, 0.0f, 0.5f, 0.5f));
        for(const unsigned int offset : {0u, 1u, 2u, 2u, 1u, 3u})
            indices.push_back(first + offset);
    };
    quad({{{-150, 0, -150}, {150, 0, -150}, {-150, 0, 150}, {150, 0, 150}}});
    for(const auto &bar : std::array<std::array<float, 2>, 4>{{{{1, 1}}, {{1, -1}}, {{-1, 1}}, {{-1, -1}}}})
    {
        const float x = bar[0] * kFrameOffset * 0.7f, z = bar[1] * kFrameOffset * 0.7f;
        quad({{{x - 2, kLampHeight - 50, z}, {x + 2, kLampHeight - 50, z}, {x - 2, kLampHeight - 10, z},
            {x + 2, kLampHeight - 10, z}}});
        quad({{{x, kLampHeight - 50, z - 2}, {x, kLampHeight - 50, z + 2}, {x, kLampHeight - 10, z - 2},
            {x, kLampHeight - 10, z + 2}}});
    }
    return MakeMesh(vertices, indices, material);
}

// Pixels where brightness falls toward the light (+x) across a lit smooth
// surface: a convex surface's own shadow ends at its terminator, so each row
// brightens monotonically toward the light.
unsigned int FacetShadows(const Pixels &image, int *strongest)
{
    unsigned int count = 0;
    *strongest = 0;
    for(int row = 0; row < kSize; ++row)
    {
        int brightest = 0;
        for(int column = 0; column < kSize; ++column)
        {
            const int value = image[(static_cast<std::size_t>(row) * kSize + column) * 4];
            if(brightest >= 40)
            {
                const int drop = brightest - value;
                if(value > 0 && drop > 0)
                    *strongest = std::max(*strongest, drop);
                if(value > 0 && drop > 24)
                    ++count;
            }
            brightest = std::max(brightest, value);
        }
    }
    return count;
}

// Point shadows fade in over 0.2 s of wall time (PointShadowCache).
template <class Frame>
Pixels Settled(Frame &&frame)
{
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(350);
    Pixels pixels = frame();
    while(std::chrono::steady_clock::now() < end)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        pixels = frame();
    }
    return pixels;
}

void Run(Priston::Platform::NativeWindowHandle window)
{
    DisableScreenSpaceEffects();
    const auto texturePath = std::filesystem::temp_directory_path() /
        ("pt-art-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count() % 1000000) + ".bmp");
    struct Cleanup
    {
        std::filesystem::path path;
        ~Cleanup()
        {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{texturePath};
    Require(Capture::Save(texturePath.string(), 2, 2, std::vector<std::uint8_t>(2 * 8, 255), false),
        "fixture texture write failed");
    TextureReference texture{};
    std::strncpy(texture.Name, texturePath.string().c_str(), sizeof(texture.Name) - 1);
    EffectMaterial material{};
    material.TextureCounter = 1;
    material.smTexture[0] = &texture;

    ModernRenderSystem renderer;
    Require(renderer.Initialize(window, kSize, kSize, false, 1), "renderer initialization failed");
    ModernStageResources cylinder, lantern;
    Require(renderer.UploadStageResources(cylinder, MakeCylinder(material)) &&
            renderer.UploadStageResources(lantern, MakeLantern(material)),
        "fixture upload failed");
    Require(renderer.UpdateStageTextures(cylinder, 0) && renderer.UpdateStageTextures(lantern, 0),
        "fixture textures are not resident");

    // Top-down: x and z across the target, y toward the viewer.
    StageShaderConstants constants{};
    constants.worldViewProjection[0] = 1.0f / kViewExtent;
    constants.worldViewProjection[9] = 1.0f / kViewExtent;
    constants.worldViewProjection[6] = -1.0f / 400.0f;
    constants.worldViewProjection[14] = 0.7f;
    constants.worldViewProjection[15] = 1.0f;
    StageShaderConstants lampConstants = constants;
    for(int channel = 0; channel < 3; ++channel)
        lampConstants.colorAdjustment[channel] = -215;
    const float black[4] = {0, 0, 0, 1};
    const auto readScene = [&] {
        Pixels pixels;
        int width = 0, height = 0;
        Require(renderer.ReadSceneColor(pixels, width, height) && width == kSize && height == kSize,
            "scene readback failed");
        return pixels;
    };
    const auto lampFrame = [&](const ModernStageResources &resource, const float light[4], bool shadows) {
        Require(renderer.BeginFrame(kSize, kSize, black), "lamp frame failed");
        DirectionalShadowFrame noSun{};
        renderer.SetDirectionalShadowFrame(&noSun);
        const POINT3D focus{static_cast<int>(light[0] * fONE), static_cast<int>(light[1] * fONE),
            static_cast<int>(light[2] * fONE)};
        renderer.SetPointShadowFocus(shadows ? &focus : nullptr);
        FramePointLights lamps{};
        lamps.count = 1;
        lamps.lights[0] = {{light[0], light[1], light[2], light[3]}, {220, 220, 220, 0}, true};
        renderer.DrawMesh(resource, lampConstants, lamps, 0, true);
        renderer.CompleteWorld();
        const auto pixels = readScene();
        renderer.EndFrame(kSize, kSize);
        return pixels;
    };

    // The cylinder by a lamp level with its axis at +x.
    const float sideLamp[4] = {140, kAxisHeight + 6, 0, 600};
    const Pixels lampShadowed = Settled([&] { return lampFrame(cylinder, sideLamp, true); });
    int lampLoss = 0;
    const unsigned int lampFacets = FacetShadows(lampShadowed, &lampLoss);
    SaveRenderEvidence(lampShadowed, kSize, kSize, "terminator-lamp");

    // The cylinder under a low sun from +x.
    const auto sunFrame = [&] {
        Require(renderer.BeginFrame(kSize, kSize, black), "sun frame failed");
        DirectionalShadowFrame sun{};
        sun.enabled = true;
        sun.strength = 1.0f;
        sun.lightDirection[0] = 1.0f;
        sun.lightDirection[1] = 0.15f;
        sun.lightDirection[2] = 0.05f;
        renderer.SetDirectionalShadowFrame(&sun);
        renderer.DrawMesh(cylinder, constants, FramePointLights{}, 0, true);
        renderer.CompleteWorld();
        const auto pixels = readScene();
        renderer.EndFrame(kSize, kSize);
        return pixels;
    };
    sunFrame();
    const Pixels sunShadowed = sunFrame();
    int sunLoss = 0;
    const unsigned int sunFacets = FacetShadows(sunShadowed, &sunLoss);
    SaveRenderEvidence(sunShadowed, kSize, kSize, "terminator-sun");

    // The lantern's own frame: the floor below receives the light unshadowed.
    const float lanternLamp[4] = {0, kLampHeight, 0, 400};
    const Pixels lanternLit = lampFrame(lantern, lanternLamp, false);
    const Pixels lanternShadowed = Settled([&] { return lampFrame(lantern, lanternLamp, true); });
    SaveRenderEvidence(lanternShadowed, kSize, kSize, "lantern-frame");
    unsigned int fixtureShadows = 0;
    for(std::size_t pixel = 0; pixel < lanternLit.size() / 4; ++pixel)
        if(lanternLit[pixel * 4] > lanternShadowed[pixel * 4] + 24)
            ++fixtureShadows;

    std::printf("lamp terminator: %u pixels (strongest %d); sun terminator: %u (strongest %d); "
                "lantern frame shadow: %u pixels\n",
        lampFacets, lampLoss, sunFacets, sunLoss, fixtureShadows);
    Require(lampFacets == 0, "the lamp's shadow darkens facets of a smooth surface facing it");
    Require(sunFacets == 0, "the sun's shadow darkens facets of a smooth surface facing it");
    Require(fixtureShadows == 0, "a lamp's own fixture shadows its light");

    // The stage casts no lamp shadows (its occlusion of its lamps is authored
    // vertex light): the cylinder leaves the floor under the lantern's lamp lit.
    const float overhead[4] = {0, 160, 0, 600};
    Require(renderer.UploadStageResources(lantern, MakeMesh([] {
        std::vector<WorldVertex> vertices;
        for(const auto &corner : std::array<std::array<float, 2>, 4>{{{{-150, -150}}, {{150, -150}}, {{-150, 150}},
                 {{150, 150}}}})
            vertices.push_back(Vertex(corner[0], 0.0f, corner[1], 0.0f, 1.0f, 0.0f, 0.5f, 0.5f));
        return vertices;
    }(), {0, 1, 2, 2, 1, 3}, material)) && renderer.UpdateStageTextures(lantern, 0), "floor upload failed");
    const auto floorFrame = [&](bool shadows) {
        Require(renderer.BeginFrame(kSize, kSize, black), "floor frame failed");
        DirectionalShadowFrame noSun{};
        renderer.SetDirectionalShadowFrame(&noSun);
        const POINT3D focus{0, static_cast<int>(overhead[1] * fONE), 0};
        renderer.SetPointShadowFocus(shadows ? &focus : nullptr);
        FramePointLights lamps{};
        lamps.count = 1;
        lamps.lights[0] = {{overhead[0], overhead[1], overhead[2], overhead[3]}, {220, 220, 220, 0}, true};
        renderer.DrawMesh(lantern, lampConstants, lamps, 0, true);
        renderer.DrawMesh(cylinder, lampConstants, lamps, 0, true);
        renderer.CompleteWorld();
        const auto pixels = readScene();
        renderer.EndFrame(kSize, kSize);
        return pixels;
    };
    const Pixels floorLit = floorFrame(false);
    const Pixels floorShadowed = Settled([&] { return floorFrame(true); });
    unsigned int castShadow = 0;
    for(std::size_t pixel = 0; pixel < floorLit.size() / 4; ++pixel)
        if(floorLit[pixel * 4] > floorShadowed[pixel * 4] + 24)
            ++castShadow;
    std::printf("stage cylinder shadow on the floor: %u pixels\n", castShadow);
    Require(castShadow == 0, "the stage cast a lamp shadow");

    // Animated models over the floor, under a lamp high at +x: a level receiver
    // R, an occluder above it on the lamp's line to R (as an animated model or
    // as stage), and T, leaning away from the lamp.
    const float highLamp[4] = {150, 200, 0, 600};
    const auto quad = [&](const std::array<std::array<float, 3>, 4> &corners, const std::array<float, 3> &normal) {
        std::vector<WorldVertex> vertices;
        for(const auto &corner : corners)
            vertices.push_back(Vertex(corner[0], corner[1], corner[2], normal[0], normal[1], normal[2], 0.5f, 0.5f));
        return MakeMesh(vertices, {0, 1, 2, 2, 1, 3}, material);
    };
    const StageMesh receiverMesh = quad({{{-40, 40, -30}, {20, 40, -30}, {-40, 40, 30}, {20, 40, 30}}}, {0, 1, 0});
    const StageMesh occluderMesh = quad({{{50, 100, -10}, {70, 100, -10}, {50, 100, 10}, {70, 100, 10}}}, {0, 1, 0});
    const StageMesh leaningMesh = quad({{{-75, 20, -20}, {-57, 44, -20}, {-75, 20, 20}, {-57, 44, 20}}},
        {-0.8f, 0.6f, 0.0f});
    ActorFrameMesh frames[3];
    ModernActorResources receiver, occluder, leaning;
    const auto animated = [&](ActorFrameMesh &frame, ModernActorResources &resource, const StageMesh &mesh) {
        auto vertices = mesh.Vertices();
        auto indices = mesh.Indices();
        auto batches = mesh.Batches();
        Require(frame.SetData(vertices, indices, batches) && renderer.UpdateDeformedResources(resource, frame, 0),
            "animated model upload failed");
    };
    animated(frames[0], receiver, receiverMesh);
    animated(frames[1], occluder, occluderMesh);
    animated(frames[2], leaning, leaningMesh);
    ModernStageResources stageOccluder;
    Require(renderer.UploadStageResources(stageOccluder, occluderMesh) && renderer.UpdateStageTextures(stageOccluder, 0),
        "stage occluder upload failed");
    const auto modelFrame = [&](std::vector<const ModernStageResources *> stage,
                                std::vector<const ModernActorResources *> models, float groundAlbedo) {
        return Settled([&] {
            Require(renderer.BeginFrame(kSize, kSize, black), "animated model frame failed");
            DirectionalShadowFrame noSun{};
            renderer.SetDirectionalShadowFrame(&noSun);
            EnvironmentLightingFrame environment{};
            environment.enabled = true;
            environment.ambient[0] = environment.ambient[1] = environment.ambient[2] = 0.1f;
            environment.lampRadiance = 0.5f;
            // The night offset of the lamp scene is the environment's own.
            std::copy_n(lampConstants.colorAdjustment, 3, environment.colorBase);
            environment.groundAlbedo = groundAlbedo;
            renderer.SetEnvironmentLightingFrame(&environment);
            const POINT3D focus{static_cast<int>(highLamp[0] * fONE), static_cast<int>(highLamp[1] * fONE), 0};
            renderer.SetPointShadowFocus(&focus);
            FramePointLights lamps{};
            lamps.count = 1;
            lamps.lights[0] = {{highLamp[0], highLamp[1], highLamp[2], highLamp[3]}, {220, 220, 220, 0}, true};
            const float anchor[3] = {};
            renderer.DrawMesh(lantern, lampConstants, lamps, 0, true);
            for(const auto *resource : stage)
                renderer.DrawMesh(*resource, lampConstants, lamps, 0, true);
            for(const auto *resource : models)
                renderer.DrawMesh(*resource, lampConstants, lamps, anchor, 0, true);
            renderer.CompleteWorld();
            const auto pixels = readScene();
            renderer.EndFrame(kSize, kSize);
            renderer.SetEnvironmentLightingFrame(nullptr);
            return pixels;
        });
    };
    // Red channel statistics over a world rectangle seen from above.
    struct Region
    {
        float mean = 0.0f;
        int largestDrop = 0;
        unsigned int darker = 0;
    };
    const auto compare = [&](const Pixels &reference, const Pixels &image, float x0, float x1, float z0, float z1) {
        Region region;
        unsigned int count = 0;
        for(int row = 0; row < kSize; ++row)
            for(int column = 0; column < kSize; ++column)
            {
                const float x = ((column + 0.5f) / kSize * 2.0f - 1.0f) * kViewExtent;
                const float z = (1.0f - (row + 0.5f) / kSize * 2.0f) * kViewExtent;
                if(x < x0 || x > x1 || std::abs(z) < z0 || std::abs(z) > z1)
                    continue;
                const std::size_t pixel = (static_cast<std::size_t>(row) * kSize + column) * 4;
                const int drop = reference[pixel] - image[pixel];
                region.mean += image[pixel];
                region.largestDrop = std::max(region.largestDrop, std::abs(drop));
                region.darker += drop > 24 ? 1u : 0u;
                ++count;
            }
        region.mean /= std::max(count, 1u);
        return region;
    };
    const Pixels receiverLit = modelFrame({}, {&receiver}, 0.0f);
    const Pixels underModel = modelFrame({}, {&receiver, &occluder}, 0.0f);
    const Pixels underStage = modelFrame({&stageOccluder}, {&receiver}, 0.0f);
    SaveRenderEvidence(underModel, kSize, kSize, "animated-under-animated");
    SaveRenderEvidence(underStage, kSize, kSize, "animated-under-stage");
    const Region receiverAlone = compare(receiverLit, receiverLit, -5, 15, 0, 8);
    const Region modelOnModel = compare(receiverLit, underModel, -5, 15, 0, 8);
    const Region stageOnModel = compare(receiverLit, underStage, -5, 15, 0, 8);
    const Region modelOnFloor = compare(modelFrame({}, {}, 0.0f), modelFrame({}, {&occluder}, 0.0f), -45, -15, 0, 12);
    const Pixels bounced = modelFrame({}, {&leaning}, 1.0f);
    const Pixels unbounced = modelFrame({}, {&leaning}, 0.0f);
    SaveRenderEvidence(bounced, kSize, kSize, "animated-ground-bounce");
    const Region leaningBounce = compare(unbounced, bounced, -72, -60, 0, 15);
    const Region floorBounce = compare(unbounced, bounced, 20, 60, 30, 60);
    const float leaningGain = leaningBounce.mean - compare(unbounced, unbounced, -72, -60, 0, 15).mean;
    std::printf("animated receiver: lit %.1f, under an animated model %d largest change, under stage %u darker "
                "pixels; animated model on the floor: %u darker pixels; ground bounce: %.1f on a model leaning "
                "away, %d largest change on the floor\n",
        receiverAlone.mean, modelOnModel.largestDrop,
        stageOnModel.darker, modelOnFloor.darker, leaningGain, floorBounce.largestDrop);
    Require(receiverAlone.mean > 60, "the lamp does not light the animated receiver");
    Require(modelOnModel.largestDrop <= 2, "an animated model shadows another from a lamp");
    Require(stageOnModel.darker == 0, "the stage shadows an animated model from a lamp");
    Require(modelOnFloor.darker > 50, "an animated model no longer shadows the stage from a lamp");
    Require(leaningGain > 8, "an animated model takes no lamp light from the ground");
    Require(floorBounce.largestDrop <= 2, "the stage takes the lamps' ground bounce");
    receiver.Shutdown();
    occluder.Shutdown();
    leaning.Shutdown();
    stageOccluder.Shutdown();
    cylinder.Shutdown();
    lantern.Shutdown();
    renderer.Shutdown();
}
} // namespace

int main(int argc, char **argv)
{
    TakeRenderEvidenceArgument(argc, argv);
    return RunRenderTest(L"Shadow artifacts", kSize, kSize, Run);
}
