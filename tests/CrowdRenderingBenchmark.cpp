#include "RenderTestWindow.h"
#include "core/AngleTables.h"
#include "game/world/StageObjects.h"
#include "render/scene/RenderSystem.h"
#include "presentation/environment/EnvironmentLighting.h"
#include "presentation/environment/RainPresentation.h"
#include "presentation/environment/StageLighting.h"
#include "platform/FileSystem.h"
#include "RenderEvidence.h"
#include "render/settings/GraphicsSettings.h"
#include <smLib3d/Library.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

// Fail-fast link hooks follow AssetRenderingTests. The benchmark never invokes
// gameplay, collision, conversion callbacks or an application message loop.
class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("Unexpected gameplay collision"); }
DWORD GetSpeedSum(char*) { throw std::runtime_error("Unexpected legacy conversion"); }
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { throw std::runtime_error("Unexpected game window pump"); }
#endif
namespace
{
using namespace Priston::Render;
void Require(bool value, const char* message) { if(!value) throw std::runtime_error(message); }

int width = 1920, height = 1009;
unsigned frameCount = 160;
// How many presented images are saved as evidence: the last frame and the
// ones every evidenceStep frames before it.
unsigned evidenceFrames = 1, evidenceStep = 1;
float rainCover = 0.0f;
unsigned multisampleLimit = 8;
unsigned terrainQuads = 0;
bool meshLevels = true;
std::string actorModel, actorSkeleton;
// Scene: stage and prop paths relative to the asset root (props as a printf
// pattern over 1..99, missing numbers skipped) and a camera in world units.
std::string stagePath = "field/ricarten/village-2.smd";
std::string propPattern = "field/ricarten/v-ani%02u.smd";
POINT3D sceneFocus{-35 * 256, 203 * 256, -17533 * 256};
std::optional<POINT3D> sceneEye;
// Where the camera looks and depth of field focuses; the focus by default.
std::optional<POINT3D> sceneLook;
unsigned actorScalePercent = 100;
// 1 the painted-style sphere, 2 the same sphere showing the physical sky.
unsigned skyBackdrop = 0;
unsigned dayMinute = 555;
// --pan: camera and focus slide along +x by this many world units
// per frame, exercising motion vectors, temporal antialiasing and motion blur.
float cameraPan = 0.0f;

unsigned Argument(const char* text, unsigned maximum)
{
    unsigned value = 0;
    const auto end = text + std::strlen(text);
    const auto parsed = std::from_chars(text, end, value);
    Require(parsed.ec == std::errc{} && parsed.ptr == end && value <= maximum, "Invalid benchmark argument");
    return value;
}

// "x,y,z" in world units to the fixed-point camera coordinates.
POINT3D Point(const char* text, const char* name)
{
    int x = 0, y = 0, z = 0;
    char tail = 0;
    Require(std::sscanf(text, "%d,%d,%d%c", &x, &y, &z, &tail) == 3 && std::abs(x) < 8000000 &&
        std::abs(y) < 8000000 && std::abs(z) < 8000000, (std::string(name) + " must be x,y,z world units").c_str());
    return {x * 256, y * 256, z * 256};
}
std::shared_ptr<const smLib3d::Model> Load(const std::filesystem::path& root, const std::filesystem::path& file,
    const std::filesystem::path& skeleton = {}, smLib3d::ImportRole role = smLib3d::ImportRole::Automatic)
{
    smLib3d::LoadOptions options;
    options.role = role;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    options.migrateTextures = false;
    options.preferCompiled = true;
    options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
    options.contentRoot = root;
    if(!skeleton.empty()) options.skeleton = root / skeleton;
    auto data = smLib3d::Load(root / file, options);
    return std::make_shared<const smLib3d::Model>(std::move(data.asset));
}
struct Instance
{
    std::shared_ptr<const smLib3d::Model> model;
    ActorFrameMesh mesh;
    ModernActorResources resource;
    smLib3d::Pose pose;
    smLib3d::Matrix root;
    float anchor[3]{};
    BatchLodState lod;
    Instance(std::shared_ptr<const smLib3d::Model> source, const std::filesystem::path& directory)
        : model(std::move(source)), pose(model) { mesh.InitializeAsset(model, directory); }
    void Update(ModernRenderSystem& renderer, unsigned frame, unsigned phase, const POINT3D& light)
    {
        const auto clip = model->Data().animations.empty() ? smLib3d::NoIndex : 0;
        pose.Evaluate(clip, (frame * 14.0 + phase * 37.0) / 1000.0, root, true);
        Require(renderer.UpdateActorResources(resource, mesh, pose, light, 1, frame * 14), "Actor upload failed");
    }
};
struct Prop
{
    std::unique_ptr<Priston::World::StageObject> object;
    ActorFrameMesh mesh;
    ModernActorResources resource;
};

// Optional high-resolution heightfield around the village: an indexed PBR stage
// asset through the production cell split and LOD generation.
// Unlit sky sphere around the camera: ground, horizon haze and zenith blue in
// linear light. Drawn as a backdrop, it feeds the environment probe.
std::shared_ptr<const smLib3d::Model> MakeSky(const float center[3])
{
    smLib3d::Asset asset;
    asset.nodes.resize(1);
    asset.materials.resize(1);
    auto& material = asset.materials.front();
    material.model = smLib3d::MaterialModel::Unlit;
    material.alphaMode = smLib3d::AlphaMode::Opaque;
    material.doubleSided = true;
    material.baseColor = {1, 1, 1, 1};
    asset.meshes.resize(1);
    auto& mesh = asset.meshes.front();
    mesh.node = 0;
    mesh.uvSets.resize(1);
    constexpr int rings = 32, segments = 64;
    constexpr double radius = 12000.0, pi = 3.14159265358979323846;
    const double zenith[3] = {0.20, 0.36, 0.70}, horizon[3] = {0.62, 0.68, 0.75}, ground[3] = {0.22, 0.19, 0.16};
    for(int ring = 0; ring <= rings; ++ring)
        for(int segment = 0; segment <= segments; ++segment)
        {
            const double theta = pi * ring / rings, phi = 2.0 * pi * segment / segments;
            const double x = std::sin(theta) * std::cos(phi), y = std::cos(theta), z = std::sin(theta) * std::sin(phi);
            const double* toward = y >= 0 ? zenith : ground;
            const double blend = y >= 0 ? std::pow(y, 0.6) : std::pow(-y, 0.4);
            mesh.positions.push_back({center[0] + x * radius, center[1] + y * radius, center[2] + z * radius});
            mesh.normals.push_back({-x, -y, -z});
            mesh.tangents.push_back({1, 0, 0, 1});
            mesh.uvSets[0].push_back({0, 0});
            mesh.colors.push_back({horizon[0] + (toward[0] - horizon[0]) * blend,
                horizon[1] + (toward[1] - horizon[1]) * blend, horizon[2] + (toward[2] - horizon[2]) * blend, 1});
        }
    for(int ring = 0; ring < rings; ++ring)
        for(int segment = 0; segment < segments; ++segment)
        {
            const auto first = static_cast<smLib3d::Index>(ring * (segments + 1) + segment);
            const auto below = first + segments + 1;
            mesh.indices.insert(mesh.indices.end(), {first, below, first + 1, first + 1, below, below + 1});
        }
    mesh.primitives = {{0, static_cast<smLib3d::Index>(mesh.indices.size()), 0}};
    return std::make_shared<const smLib3d::Model>(std::move(asset));
}

std::shared_ptr<const smLib3d::Model> MakeTerrain(const float center[3], unsigned quads)
{
    constexpr double kHalfExtent = 8000.0;
    smLib3d::Asset asset;
    asset.kind = smLib3d::AssetKind::Stage;
    asset.materials.resize(1);
    auto& material = asset.materials[0];
    material.model = smLib3d::MaterialModel::MetallicRoughness;
    material.baseColor = {0.30, 0.40, 0.22, 1};
    material.roughness = 0.95;
    asset.meshes.resize(1);
    auto& mesh = asset.meshes[0];
    mesh.uvSets.resize(1);
    const auto elevation = [&](double x, double z) {
        return center[1] - 80.0 + 30.0 * std::sin(x * 0.004) * std::cos(z * 0.003) +
            10.0 * std::sin(x * 0.021 + z * 0.017) + 0.06 * std::max(0.0, std::hypot(x, z) - 2500.0);
    };
    for(unsigned row = 0; row <= quads; ++row)
        for(unsigned column = 0; column <= quads; ++column)
        {
            const double x = -kHalfExtent + 2.0 * kHalfExtent * column / quads;
            const double z = -kHalfExtent + 2.0 * kHalfExtent * row / quads;
            const double dx = (elevation(x + 1, z) - elevation(x - 1, z)) / 2, dz = (elevation(x, z + 1) - elevation(x, z - 1)) / 2;
            const double length = std::sqrt(dx * dx + 1 + dz * dz);
            mesh.positions.push_back({center[0] + x, elevation(x, z), center[2] + z});
            mesh.normals.push_back({-dx / length, 1 / length, -dz / length});
            mesh.uvSets[0].push_back({x / 64, z / 64});
        }
    const auto vertex = [&](unsigned column, unsigned row) { return static_cast<smLib3d::Index>(row * (quads + 1) + column); };
    for(unsigned row = 0; row < quads; ++row)
        for(unsigned column = 0; column < quads; ++column)
            mesh.indices.insert(mesh.indices.end(), {vertex(column, row), vertex(column, row + 1), vertex(column + 1, row),
                vertex(column + 1, row), vertex(column, row + 1), vertex(column + 1, row + 1)});
    mesh.primitives = {{0, static_cast<smLib3d::Index>(mesh.indices.size()), 0}};
    return std::make_shared<const smLib3d::Model>(asset);
}

void Run(Priston::Platform::NativeWindowHandle window, const std::filesystem::path& assetRoot,
    unsigned count, bool withProps, bool night, bool localShadows)
{
    const POINT3D focus = sceneFocus;
    const POINT3D camera = sceneEye.value_or(POINT3D{focus.x, focus.y + 450 * 256, focus.z + 850 * 256});
    const float anchor[]{focus.x / 256.f, focus.y / 256.f, focus.z / 256.f};
    auto environment = Priston::Presentation::ResolveEnvironmentLighting(night ? 0.f : static_cast<float>(dayMinute), rainCover, rainCover);
    environment.sceneExposure = environment.exposure;
    POINT3D light{int(std::lround(environment.toSun[0] * 256)),
        int(std::lround(environment.toSun[1] * 256)), int(std::lround(environment.toSun[2] * 256))};
    DirectionalShadowFrame sun{};
    sun.focus = focus;
    std::copy_n(environment.toSun, 3, sun.lightDirection);
    sun.strength = Priston::Presentation::DirectionalShadowOpacity(environment);
    sun.enabled = sun.strength > 0.001f;
    StageShaderConstants constants{};
    const POINT3D look = sceneLook.value_or(focus);
    BuildWorldViewProjection(constants.worldViewProjection, camera, look, width, height, .8f, 16.f, kSceneFarPlane);
    constants.alphaRef = 60.f / 255.f;
    // Ricarten's night base light as the game applies it: sky RGB (-50, 0, 10)
    // less darkness 145.
    if(night)
    {
        constants.colorAdjustment[0] = -195.f;
        constants.colorAdjustment[1] = -145.f;
        constants.colorAdjustment[2] = -135.f;
    }
    std::copy_n(constants.colorAdjustment, 3, environment.colorBase);
    constants.cameraPosition[0] = camera.x / 256.f;
    constants.cameraPosition[1] = camera.y / 256.f;
    constants.cameraPosition[2] = camera.z / 256.f;
    ModernRenderSystem renderer;
    // --rain: the rain falls on flat ground at the focus's height, in a breeze, lit like the game's drops.
    Priston::Presentation::RainPresentation rain;
    const float rainWind[2] = {60.0f, 20.0f};
    float rainLight[3];
    for(int channel = 0; channel < 3; ++channel)
        rainLight[channel] = environment.ambient[channel] + 0.25f * environment.sunlight[channel];
    const float ground = focus.y / 256.f;
    const auto rainSurface = [ground](float, float) { return ground; };
    Require(renderer.Initialize(window, width, height, false, multisampleLimit), "Renderer init failed");
    renderer.SetDiagnosticsEnabled(true);
    // The client keeps its compressed textures under its working directory.
    SetCompressedTextureCacheDirectory(assetRoot / "cache" / "textures");
    const auto stageDirectory = (assetRoot / stagePath).parent_path();
    auto stage = Load(assetRoot, stagePath, {}, smLib3d::ImportRole::Stage);
    StageMesh stageMesh;
    Require(stageMesh.BuildFromAsset(stage, stageDirectory), "Stage mesh failed");
    ModernStageResources stageResource;
    Require(renderer.UploadStageResources(stageResource, stageMesh), "Stage upload failed");
    Require(renderer.UpdateStageTextures(stageResource, 0), "Stage textures failed");
    StageMesh terrainMesh;
    ModernStageResources terrainResource;
    BatchLodState terrainLod;
    if(terrainQuads)
    {
        Require(terrainMesh.BuildFromAsset(MakeTerrain(anchor, terrainQuads), stageDirectory), "Terrain mesh failed");
        const auto baseTriangles = terrainMesh.Indices().size() / 3;
        if(meshLevels)
        {
            const auto start = std::chrono::steady_clock::now();
            Require(terrainMesh.ApplyLods(BuildMeshLods(terrainMesh.LodInput())), "Terrain LOD failed");
            std::printf("terrain LOD generation: %.1f ms\n",
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        }
        Require(renderer.UploadStageResources(terrainResource, terrainMesh), "Terrain upload failed");
        Require(renderer.UpdateStageTextures(terrainResource, 0), "Terrain textures failed");
        std::printf("terrain: vertices=%zu triangles=%zu batches=%zu levels=%d\n", terrainMesh.Vertices().size(),
            baseTriangles, terrainMesh.Batches().size(), meshLevels ? 1 : 0);
    }
    FramePointLights lamps{}, objectLamps{};
    if(night) for(const auto& lamp : stage->Data().lights)
    {
        if((lamp.flags & smLib3d::LightDynamic) == 0) continue;
        const auto pos = lamp.position + stage->Data().origin;
        const float dx = camera.x / 256.f - float(pos.x), dy = camera.y / 256.f - float(pos.y), dz = camera.z / 256.f - float(pos.z);
        if(dx*dx + dy*dy + dz*dz >= 0x300000 || std::abs(dx) >= 0x2000 || std::abs(dz) >= 0x2000) continue;
        auto& pool = lamp.flags & smLib3d::LightObject ? objectLamps : lamps;
        if(pool.count == 64) continue;
        auto& output = pool.lights[pool.count++];
        output.positionRange[0] = float(pos.x); output.positionRange[1] = float(pos.y); output.positionRange[2] = float(pos.z);
        output.positionRange[3] = float(lamp.range * 256);
        const double rgb[]{lamp.color.x, lamp.color.y, lamp.color.z};
        for(unsigned c = 0; c < 3; ++c)
        {
            const int channel = int(std::lround(rgb[c] * 255));
            output.color[c] = float(lamp.flags & smLib3d::LightNight ? Priston::Presentation::NightLampChannel(channel, 145, 0.0f) : (channel * 145) >> 8);
        }
        output.castsShadow = true;
    }
    const auto worldLamps = lamps;
    std::copy_n(objectLamps.lights, objectLamps.count, lamps.lights + lamps.count);
    lamps.count += objectLamps.count;
    // The scene's lamps stay the same every frame, as the game's light state between its changes.
    lamps.revision = 1;
    std::printf("light pools: world=%u object=%u\n", worldLamps.count, objectLamps.count);
    std::vector<std::unique_ptr<Prop>> props;
    if(withProps) for(unsigned i = 1; i <= 99; ++i)
    {
        char path[260]; std::snprintf(path, sizeof(path), propPattern.c_str(), i);
        if(!std::filesystem::exists(assetRoot / path)) continue;
        auto model = Load(assetRoot, path);
        auto prop = std::make_unique<Prop>();
        prop->object = std::make_unique<Priston::World::StageObject>(model, stageDirectory, 0);
        prop->mesh.InitializeAsset(model, stageDirectory);
        Require(renderer.UpdateActorResources(prop->resource, prop->mesh, prop->object->Evaluate(), light, 1, 0), "Prop upload failed");
        props.push_back(std::move(prop));
    }
    std::vector<std::unique_ptr<Instance>> actors;
    if(count)
    {
        const bool custom = !actorModel.empty();
        const auto npc = custom ? Load(assetRoot, actorModel, actorSkeleton) : Load(assetRoot, "char/npc/Ahin/Ahin.smd", "char/npc/Ahin/Ahin.smb");
        const auto monster = custom ? npc : Load(assetRoot, "char/monster/Chimera/kimera_A.smd", "char/monster/Chimera/kimera_A.smb");
        const auto npcDirectory = custom ? (assetRoot / actorModel).parent_path() : assetRoot / "char/npc/Ahin";
        const auto monsterDirectory = custom ? npcDirectory : assetRoot / "char/monster/Chimera";
        // Levels depend only on topology, so every instance of a model reuses one result.
        std::map<const smLib3d::Model*, MeshLodLevels> levels;
        const double scale = actorScalePercent / 100.0;
        for(unsigned i = 0; i < count; ++i)
        {
            auto actor = std::make_unique<Instance>(i % 2 ? monster : npc, i % 2 ? monsterDirectory : npcDirectory);
            if(meshLevels)
            {
                auto found = levels.find(actor->model.get());
                if(found == levels.end())
                {
                    const auto start = std::chrono::steady_clock::now();
                    found = levels.emplace(actor->model.get(), BuildMeshLods(actor->mesh.LodInput())).first;
                    std::printf("actor LOD generation: %.1f ms\n",
                        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
                }
                if(!found->second.batches.empty())
                    Require(actor->mesh.ApplyLods(found->second), "Actor LOD failed");
            }
            // Up to 30 actors keep the original six-wide block; a larger crowd fills a 24-wide square around it.
            const int columns = count <= 30 ? 6 : 24, spacing = count <= 30 ? 70 : 48;
            const int rows = static_cast<int>((count + columns - 1) / columns);
            actor->anchor[0] = anchor[0] + (int(i % columns) - columns / 2) * spacing;
            actor->anchor[1] = anchor[1];
            actor->anchor[2] = anchor[2] + (int(i / columns) - (count <= 30 ? 2 : rows / 2)) * spacing;
            for(unsigned c = 0; c < 3; ++c) actor->root(c, c) = scale;
            for(unsigned c = 0; c < 3; ++c) actor->root(c, 3) = actor->anchor[c];
            actor->Update(renderer, 0, i, light);
            actors.push_back(std::move(actor));
        }
    }
    std::printf("Renderer-only %s: actors=%u, props=%zu, night=%d, local=%d, lights=%u, vertices=%zu, faces=%zu, batches=%zu; fixed camera; no HUD/game simulation\n",
        stagePath.c_str(), count, props.size(), night, localShadows, lamps.count, stageMesh.Vertices().size(), stageMesh.Indices().size()/3, stageMesh.Batches().size());
    std::printf("Sun direction (%.3f, %.3f, %.3f)\n", environment.toSun[0], environment.toSun[1], environment.toSun[2]);
    const float background[]{.05f,.08f,.12f,1};
    ActorFrameMesh skyMesh;
    ModernActorResources skyResource;
    if(skyBackdrop)
    {
        skyMesh.InitializeAsset(MakeSky(constants.cameraPosition), {});
        Require(renderer.UpdateDynamicResources(skyResource, skyMesh, 0), "Sky upload failed");
    }
    // Loading, as a stage preload does: wait for the asset textures prepared on
    // worker threads so that measured frames do not stream them in.
    for(unsigned i = 0; i < actors.size(); ++i) actors[i]->Update(renderer, 0, i, light);
    renderer.FinishAssetTextures();
    Require(renderer.UpdateStageTextures(stageResource, 0), "Stage textures failed");
    if(terrainQuads) Require(renderer.UpdateStageTextures(terrainResource, 0), "Terrain textures failed");
    for(unsigned frame = 0; frame < frameCount; ++frame)
    {
        // The camera target stands for the player that depth of field keeps sharp.
        POINT3D viewFocus = look;
        if(cameraPan != 0.0f)
        {
            const int shift = static_cast<int>(std::lround(cameraPan * 256.0f * static_cast<float>(frame)));
            const POINT3D pannedCamera{camera.x + shift, camera.y, camera.z};
            viewFocus.x += shift;
            BuildWorldViewProjection(constants.worldViewProjection, pannedCamera, viewFocus, width, height, .8f, 16.f,
                kSceneFarPlane);
            constants.cameraPosition[0] = pannedCamera.x / 256.f;
        }
        Require(renderer.BeginFrame(width, height, background), "Frame begin failed");
        renderer.SetDirectionalShadowFrame(&sun);
        renderer.SetEnvironmentLightingFrame(&environment);
        renderer.SetPointShadowFocus(localShadows ? &focus : nullptr);
        renderer.SetViewFocus(&viewFocus);
        if(skyBackdrop)
        {
            const float origin[3]{};
            auto skyConstants = constants;
            skyConstants.atmosphere[0] = skyBackdrop == 2 ? 1.0f : 0.0f;
            renderer.DrawMesh(skyResource, skyConstants, FramePointLights{}, origin, frame * 14, false, true);
        }
        for(unsigned i = 0; i < actors.size(); ++i)
        {
            auto& actor = *actors[i]; actor.Update(renderer, frame, i, light);
            LodView view{&actor.lod, frame ? 1.0f / 60.0f : 0.0f, width, height};
            renderer.DrawMesh(actor.resource, constants, lamps, actor.anchor, frame * 14, true, false, {}, {},
                meshLevels ? &view : nullptr, &actor);
        }
        renderer.DrawMesh(stageResource, constants, worldLamps, frame * 14, true);
        renderer.RequestWorldViewEffects();
        if(terrainQuads)
        {
            LodView view{&terrainLod, frame ? 1.0f / 60.0f : 0.0f, width, height};
            renderer.DrawMesh(terrainResource, constants, worldLamps, frame * 14, true, meshLevels ? &view : nullptr);
        }
        for(auto& prop : props)
        {
            prop->object->Advance(frame * 14);
            Require(renderer.UpdateActorResources(prop->resource, prop->mesh, prop->object->Evaluate(), light, 1, frame * 14), "Prop frame upload failed");
            const auto p = prop->object->Anchor(); const float a[]{p.x / 256.f, p.y / 256.f, p.z / 256.f};
            renderer.DrawMesh(prop->resource, constants, lamps, a, frame * 14, true);
        }
        renderer.CompleteWorld();
        if(rainCover > 0.0f)
        {
            const float eye[3] = {constants.cameraPosition[0], constants.cameraPosition[1], constants.cameraPosition[2]};
            const float player[3] = {focus.x / 256.f, ground, focus.z / 256.f};
            float forward[2] = {look.x / 256.f - eye[0], look.z / 256.f - eye[2]};
            const float length = std::max(std::hypot(forward[0], forward[1]), 1e-3f);
            forward[0] /= length;
            forward[1] /= length;
            const float right[3] = {-forward[1], 0.0f, forward[0]};
            const float centre[3] = {eye[0] + forward[0] * Priston::Render::kRainVolumeAhead, eye[1],
                eye[2] + forward[1] * Priston::Render::kRainVolumeAhead};
            const auto &rainFrame = rain.Update(eye, player, right, 1.0f / 60.0f, rainCover, rainWind, rainLight, rainSurface);
            renderer.DrawRain(rainFrame, constants.worldViewProjection, eye, centre, 0.5f / std::tan(0.4f), width, height);
        }
        // Optional visual verification only. Readback is deliberately absent
        // from measured runs and uses the existing public GPU resource owner.
        if(frame == frameCount - 1 && !RenderEvidenceDirectory().empty())
        {
            smLib3d::Image image;
            int capturedWidth = 0, capturedHeight = 0;
            // The scene has the RenderScale share of the output's size.
            Require(renderer.ReadSceneColor(image.rgba, capturedWidth, capturedHeight) &&
                capturedWidth > 0 && capturedWidth <= width && capturedHeight > 0 && capturedHeight <= height,
                "Scene readback failed");
            SaveRenderEvidence(image.rgba, capturedWidth, capturedHeight, "crowd-" + std::to_string(count) +
                (night ? "-night" : "-day") + (withProps ? "-props" : "-no-props") +
                (localShadows ? "-local" : "-no-local"));
        }
        const unsigned framesBeforeLast = frameCount - 1 - frame;
        const bool composedEvidence = framesBeforeLast % evidenceStep == 0 &&
            framesBeforeLast / evidenceStep < evidenceFrames && !RenderEvidenceDirectory().empty();
        if(composedEvidence)
            renderer.CaptureNextComposition();
        Require(renderer.EndFrame(width, height), "Frame end failed");
        if(composedEvidence)
        {
            // The presented image: temporal resolve and post-processing included.
            smLib3d::Image image;
            int capturedWidth = 0, capturedHeight = 0;
            Require(renderer.CapturedComposition(image.rgba, capturedWidth, capturedHeight), "Composition capture failed");
            SaveRenderEvidence(image.rgba, capturedWidth, capturedHeight, "crowd-" + std::to_string(count) +
                (night ? "-night" : "-day") + "-composed" +
                (evidenceFrames > 1 ? "-" + std::to_string(frame) : std::string()));
        }
        if(frame == frameCount - 1)
        {
            const auto& d = renderer.Diagnostics();
            Require(d.worldDraws > 0 && d.triangles > 0, "Crowd fixture submitted no visible geometry");
            std::printf("draws=%llu skinned=%llu triangles=%llu shadowDraws=%llu local=%u/%u/%u localDraws=%llu cpuLocal=%.3f sampleCount=%u GPUworld=%.3f\n",
                static_cast<unsigned long long>(d.worldDraws), static_cast<unsigned long long>(d.skinnedDraws),
                static_cast<unsigned long long>(d.triangles), static_cast<unsigned long long>(d.shadowDraws),
                d.pointShadowCandidates, d.pointShadowResidents, d.pointShadowUpdates,
                static_cast<unsigned long long>(d.pointShadowDraws), d.pointShadowCpuMs,
                d.sampleCount, d.gpu.sample.milliseconds[0]);
        }
    }
    for(auto& actor : actors) actor->resource.Shutdown();
    for(auto& prop : props) prop->resource.Shutdown();
    stageResource.Shutdown();
    terrainResource.Shutdown();
    renderer.Shutdown();
}
}
int main(int argc, char** argv)
{
    int result = 0;
    try
    {
        TakeRenderEvidenceArgument(argc, argv);
        // Graphics options as ptReg.rgx keys ("--set Key=Value", repeatable) over the
        // game's default High preset.
        std::map<std::string, std::string> graphicsValues{{"GraphicsPreset", "High"}};
        for(std::string set; !(set = TakeArgument(argc, argv, "--set")).empty();)
        {
            const auto separator = set.find('=');
            Require(separator != std::string::npos && separator > 0, "--set expects Key=Value");
            graphicsValues[set.substr(0, separator)] = set.substr(separator + 1);
        }
        auto graphics = Priston::Render::ReadGraphicsSettings([&](const char* key) -> const char* {
            const auto found = graphicsValues.find(key);
            return found == graphicsValues.end() ? nullptr : found->second.c_str();
        });
        multisampleLimit = graphics.MultisampleLimit();
        if(const auto value = TakeArgument(argc, argv, "--frames"); !value.empty())
        {
            frameCount = Argument(value.c_str(), 100000);
            Require(frameCount >= 64, "--frames must be at least 64");
        }
        if(const auto value = TakeArgument(argc, argv, "--evidence-frames"); !value.empty())
            evidenceFrames = std::max(Argument(value.c_str(), 64), 1u);
        if(const auto value = TakeArgument(argc, argv, "--evidence-step"); !value.empty())
            evidenceStep = std::max(Argument(value.c_str(), 1000), 1u);
        if(const auto value = TakeArgument(argc, argv, "--rain"); !value.empty())
            rainCover = Argument(value.c_str(), 100) / 100.0f;
        if(const auto value = TakeArgument(argc, argv, "--terrain"); !value.empty())
            terrainQuads = Argument(value.c_str(), 4096);
        if(const auto value = TakeArgument(argc, argv, "--lod"); !value.empty())
            meshLevels = Argument(value.c_str(), 1) != 0;
        if(const auto value = TakeArgument(argc, argv, "--actor"); !value.empty())
            actorModel = value;
        if(const auto value = TakeArgument(argc, argv, "--skeleton"); !value.empty())
            actorSkeleton = value;
        if(const auto value = TakeArgument(argc, argv, "--stage"); !value.empty())
            stagePath = value;
        if(const auto value = TakeArgument(argc, argv, "--props"); !value.empty())
        {
            propPattern = value;
            Require(propPattern.find("%02u") != std::string::npos && propPattern.find('%') == propPattern.rfind('%'),
                "--props must contain exactly one %02u");
        }
        if(const auto value = TakeArgument(argc, argv, "--focus"); !value.empty())
            sceneFocus = Point(value.c_str(), "--focus");
        if(const auto value = TakeArgument(argc, argv, "--eye"); !value.empty())
            sceneEye = Point(value.c_str(), "--eye");
        if(const auto value = TakeArgument(argc, argv, "--look"); !value.empty())
            sceneLook = Point(value.c_str(), "--look");
        if(const auto value = TakeArgument(argc, argv, "--pan"); !value.empty())
            cameraPan = static_cast<float>(Argument(value.c_str(), 1000));
        if(const auto value = TakeArgument(argc, argv, "--minute"); !value.empty())
            dayMinute = Argument(value.c_str(), 1439);
        if(const auto value = TakeArgument(argc, argv, "--backdrop"); !value.empty())
            skyBackdrop = Argument(value.c_str(), 2);
        if(const auto value = TakeArgument(argc, argv, "--actor-scale"); !value.empty())
            actorScalePercent = std::max(Argument(value.c_str(), 100000), 1u);
        if(const auto value = TakeArgument(argc, argv, "--scale"); !value.empty())
        {
            const auto percent = Argument(value.c_str(), 400);
            Require(percent >= 50, "--scale must be 50..400");
            width = static_cast<int>(1920 * percent / 100);
            height = static_cast<int>(1009 * percent / 100);
        }
        if(argc != 6 && argc != 7)
        {
            std::fprintf(stderr, "Usage: PristonCrowdRenderingBenchmark [options] trace.csv actors[0..600] props[0|1] "
                "night[0|1] local[0|1] [client-assets-root]\n"
                "Options: --stage path --props pattern%%02u --focus x,y,z --eye x,y,z --look x,y,z --minute 0..1439\n"
                "  --pan units\n"
                "  --frames n --scale 50..400 --rain 0..100 --terrain quads --lod 0|1 --actor path\n"
                "  --skeleton path (bones of the --actor model)\n"
                "  --actor-scale percent --backdrop 0|1|2 --set Key=Value --evidence directory\n"
                "  --evidence-frames n --evidence-step k (n presented frames, k frames apart, ending at the last)\n");
            return 1;
        }
        const auto count = Argument(argv[2], 600);
        const bool props = Argument(argv[3], 1) != 0, night = Argument(argv[4], 1) != 0,
            local = Argument(argv[5], 1) != 0;
        const auto trace = Priston::Platform::NormalizeAssetPath(argv[1]);
        Require(!std::filesystem::exists(trace), "Trace already exists; use a new output path");
        const auto root = Priston::Platform::NormalizeAssetPath(argc == 7 ? argv[6] : "bin/Client");
        Require(std::filesystem::is_directory(root), "Client asset root does not exist");
        const std::string scene = "stage=" + stagePath + "; props=" + (props ? propPattern : std::string("none")) +
            "; focus=" + std::to_string(sceneFocus.x / 256) + "," + std::to_string(sceneFocus.y / 256) + "," +
            std::to_string(sceneFocus.z / 256) + "; eye=" + (sceneEye ? std::to_string(sceneEye->x / 256) + "," +
            std::to_string(sceneEye->y / 256) + "," + std::to_string(sceneEye->z / 256) : std::string("default")) +
            "; night=" + (night ? "1" : "0") + "; minute=" + std::to_string(night ? 0u : dayMinute) + "; local=" + (local ? "1" : "0") +
            "; rain=" + std::to_string(static_cast<int>(rainCover * 100)) +
            "; msaaLimit=" + std::to_string(multisampleLimit) +
            "; size=" + std::to_string(width) + "x" + std::to_string(height) +
            "; terrain=" + std::to_string(terrainQuads) + "; lod=" + (meshLevels ? "1" : "0") +
            "; actor=" + (actorModel.empty() ? std::string("Ahin/Chimera") : actorModel) +
            "; actorScale=" + std::to_string(actorScalePercent) + "%" +
            "; backdrop=" + std::to_string(skyBackdrop) + "; no HUD/simulation; per-instance resources";
        Priston::Render::SetGraphicsSettings(graphics);
        auto developer = Priston::Render::ReadDeveloperSettings([&](const char* key) -> const char* {
            const auto found = graphicsValues.find(key);
            return found == graphicsValues.end() ? nullptr : found->second.c_str();
        });
        developer.frameMetricsPath = trace;
        developer.metricsScene = scene;
        developer.metricsEntityCount = argv[2];
        Priston::Render::SetDeveloperSettings(developer);
        initSinCos();
        const auto window = CreateRenderTestWindow(L"Ricarten crowd probe", width, height, true);
        Require(window != nullptr, "Window failed");
        try { Run(window, root, count, props, night, local); }
        catch(const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); result = 1; }
        DestroyRenderTestWindow(window);
        std::ifstream capture(trace);
        const std::string contents{std::istreambuf_iterator<char>(capture), {}};
        Require(contents.find("\"captureComplete\",\"true\"") != std::string::npos,
            "Metrics capture did not complete; check output directory and writer errors");
        Require(contents.find("\ngpu,") != std::string::npos, "No GPU timing samples were recorded");
    }
    catch(const std::exception& error) { std::fprintf(stderr,"%s\n",error.what()); return 1; }
    return result;
}
