#include "core/AngleTables.h"
#include "render/backends/BackendTypes.h"
#include "render/scene/RenderMath.h"
#include "render/scene/WorldFrameResources.h"
#include "render/scene/ShadowFrameResources.h"
#include <smLib3d/Library.h>
#include "RenderTestWindow.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>

// Unused game hooks referenced by the remaining legacy RenderMesh translation
// unit. A native model test must never reach them.
class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("Native mesh reached legacy collision"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("Native mesh reached legacy asset cache"); }
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { throw std::runtime_error("Native mesh reached legacy message pump"); }
#endif

namespace
{
using namespace Priston::Render;
void Require(bool value, const char *message)
{
    if (!value) throw std::runtime_error(message);
}
struct Fixture
{
    static constexpr unsigned size = 256;
    ModernRenderBackend backend;
    ModernStageRenderer renderer;
    ModernTextureCache textures;
    StageShaderConstants constants{};
    Fixture()
    {
        constants.worldViewProjection[0] = constants.worldViewProjection[5] =
            constants.worldViewProjection[10] = constants.worldViewProjection[15] = 1;
        constants.cameraPosition[2] = -2;
        constants.environmentAmbient[0] = constants.environmentAmbient[1] = constants.environmentAmbient[2] = 1;
        constants.environmentAmbient[3] = 1;
        constants.environmentToSun[2] = -1;
        // A ground as bright as the sky: the ambient is the same in every direction.
        constants.environmentSunlight[3] = 1;
    }
    smLib3d::Image Read()
    {
        smLib3d::Image image;
        image.width = image.height = size;
        image.rgba.resize(size * size * 4);
        int width = 0, height = 0;
        Require(backend.ReadPresentation(image.rgba, width, height) && width == static_cast<int>(size) &&
            height == static_cast<int>(size), "Back buffer readback failed");
        return image;
    }
    smLib3d::Image ReadDepth(ModernShadowMap &map)
    {
        std::vector<float> depth(size * size);
        std::vector<unsigned char> bytes;
        Require(backend.Device()->ReadImage(*map.DepthResources()[0], 0, 0, bytes) &&
            bytes.size() == depth.size() * sizeof(float), "Shadow readback failed");
        std::memcpy(depth.data(), bytes.data(), bytes.size());
        smLib3d::Image image;
        image.width = image.height = size; image.rgba.resize(size * size * 4, 255);
        for (unsigned i = 0; i < size * size; ++i) image.rgba[i * 4] = static_cast<unsigned char>(std::round(depth[i] * 255));
        return image;
    }
    smLib3d::Image Draw(const std::shared_ptr<const smLib3d::Model> &model, double time = -1,
        bool shadow = false, bool gpu = true, const smLib3d::Matrix &root = {}, bool expectDraw = true)
    {
        ActorFrameMesh source;
        source.InitializeAsset(model, {});
        smLib3d::Pose pose(model);
        if (time >= 0) pose.Evaluate(0, time, false);
        pose.SetRootTransform(root);
        const POINT3D light{91, 183, -117};
        ModernMesh mesh;
        ModernActorResources actor;
        auto drawConstants = constants;
        if(gpu)
        {
            Require(actor.UpdateAsset(backend.Device(), backend.Context(), source, pose, light, 1, 0, nullptr),
                "Native actor upload failed");
            Require(actor.IsSkinned(), "GPU comparison unexpectedly used CPU fallback");
            const auto &parameters = actor.SkinningParameters();
            std::copy_n(parameters.origin, 4, drawConstants.actorOrigin);
            std::copy_n(parameters.light, 4, drawConstants.actorSkinLight);
        }
        else
        {
            source.UpdateAssetPose(pose, &light);
            Require(mesh.UpdateDynamic(backend.Device(), backend.Context(), source), "Native mesh upload failed");
        }
        std::vector<WorldBatchState> batches;
        std::vector<ModernBatchTextureSet> bindings;
        for (const auto &batch : source.Batches())
        {
            batches.push_back(CaptureWorldBatchState(batch, 0));
            bindings.emplace_back();
            for (unsigned slot = 0; slot < kMaxMaterialTextureStages; ++slot)
                if (const auto *texture = ResolveAssetBatchTexture(batch, 0, slot))
                {
                    const auto usage = ResolveAssetTextureUsage(batch, slot);
                    auto handle = textures.LoadAsset(backend.Device(), backend.Context(), *texture, {}, usage, this);
                    if (handle == ModernTextureHandle{})
                    {
                        textures.FinishPreparedTextures(backend.Device());
                        handle = textures.LoadAsset(backend.Device(), backend.Context(), *texture, {}, usage, this);
                    }
                    bindings.back().stages[slot] = handle;
                    Require(bindings.back().stages[slot] != ModernTextureHandle{} || !expectDraw,
                        "Native texture upload failed");
                }
        }
        Require(backend.BeginFrame(), "Begin frame failed");
        backend.Clear(0, 0, 0, 1);
        renderer.ResetStatistics();
        if (shadow)
        {
            ModernShadowMap map;
            Require(map.Initialize(backend.Device(), size), "Shadow map allocation failed");
            std::vector<ShadowBatchState> casters;
            for (const auto &batch : source.Batches()) casters.push_back(CaptureShadowBatchState(batch, 0));
            map.BeginCascade(backend.Context(), 0);
            if(gpu)
                renderer.DrawSkinnedShadow(backend.Context(), *actor.CaptureSkinnedGeometry(), casters,
                    actor.PaletteData(), actor.BoneCount(), drawConstants, &bindings);
            else renderer.DrawShadow(backend.Context(), mesh, drawConstants, casters, &bindings);
            map.EndCascades(backend.Context());
            auto image = ReadDepth(map);
            textures.ReleaseOwner(this);
            return image;
        }
        if(gpu)
        {
            const float anchor[3]{};
            renderer.DrawSkinned(backend.Context(), *actor.CaptureSkinnedGeometry(), batches,
                actor.PaletteData(), actor.BoneCount(), drawConstants, {}, anchor, true, &bindings);
        }
        else renderer.Draw(backend.Context(), mesh, drawConstants, {}, batches, true, &bindings);
        Require((renderer.Statistics().submittedDraws > 0) == expectDraw,
            expectDraw ? "Native material was skipped" : "Missing Priston base texture produced a draw");
        auto image = Read();
        textures.ReleaseOwner(this);
        return image;
    }
    smLib3d::Image Draw(smLib3d::Asset asset, bool shadow = false)
    { return Draw(std::make_shared<const smLib3d::Model>(std::move(asset)), -1, shadow); }
};
unsigned Center(const smLib3d::Image &image, unsigned channel = 0)
{
    return image.rgba[(image.height / 2 * image.width + image.width / 2) * 4 + channel];
}
smLib3d::Asset Triangle()
{
    smLib3d::Asset asset;
    asset.nodes.resize(1);
    asset.materials.resize(1);
    auto &material = asset.materials.front();
    material.model = smLib3d::MaterialModel::Unlit;
    material.alphaMode = smLib3d::AlphaMode::Opaque;
    material.baseColor = {0.18, 0.18, 0.18, 1};
    asset.meshes.resize(1);
    auto &mesh = asset.meshes.front();
    mesh.node = 0;
    mesh.positions = {{-1, -1, 0.5}, {3, -1, 0.5}, {-1, 3, 0.5}};
    mesh.normals.resize(3, {0, 0, -1});
    mesh.tangents.resize(3, {1, 0, 0, -1});
    mesh.uvSets = {{{0, 0}, {2, 0}, {0, 2}}};
    mesh.indices = {0, 1, 2};
    mesh.primitives = {{0, 3, 0}};
    return asset;
}
void AddTexture(smLib3d::Asset &asset, smLib3d::TextureSemantic semantic,
    std::vector<unsigned char> pixels, unsigned width = 1)
{
    smLib3d::Image image;
    image.width = width; image.height = 1; image.rgba = std::move(pixels);
    smLib3d::Texture texture;
    texture.encodedImage = smLib3d::EncodePng(image);
    texture.colorSpace = semantic == smLib3d::TextureSemantic::BaseColor || semantic == smLib3d::TextureSemantic::Emissive ?
        smLib3d::ColorSpace::Srgb : smLib3d::ColorSpace::Linear;
    smLib3d::TextureBinding binding;
    binding.texture = asset.textures.size(); binding.semantic = semantic;
    asset.textures.push_back(std::move(texture));
    asset.materials[0].textures.push_back(binding);
}

// Runs a resource update; textures still being prepared are awaited and the
// update repeated, as the next frame would.
template <class Update> bool Prepared(Fixture &fixture, Update &&update)
{
    if (!update()) return false;
    if (!fixture.textures.PreparingTextures()) return true;
    fixture.textures.FinishPreparedTextures(fixture.backend.Device());
    return update();
}

void CompareDeformationImages(const smLib3d::Image &cpu, const smLib3d::Image &gpu)
{
    Require(cpu.rgba.size() == gpu.rgba.size(), "Deformation image dimensions differ");
    std::uint64_t difference = 0;
    unsigned changedPixels = 0;
    for(std::size_t i = 0; i < cpu.rgba.size(); i += 4)
    {
        unsigned maximum = 0;
        for(unsigned channel = 0; channel < 3; ++channel)
        {
            const auto delta = static_cast<unsigned>(std::abs(int(cpu.rgba[i + channel]) - int(gpu.rgba[i + channel])));
            difference += delta;
            maximum = std::max(maximum, delta);
        }
        changedPixels += maximum > 3;
    }
    // Floating point edge coverage may differ at a few pixels; a shifted mesh,
    // normal frame or second UV set cannot hide within this aggregate bound.
    Require(difference <= cpu.width * cpu.height / 2 && changedPixels <= cpu.width / 4,
        "GPU deformation differs from CPU positions, normals, tangents, light or second UV set");
}

void WeightedDeformation(Fixture &fixture)
{
    const auto saved = fixture.constants;
    auto asset = Triangle();
    asset.origin = {0.15, -0.1, 0.05};
    asset.nodes.resize(4);
    for(unsigned joint = 0; joint < 4; ++joint)
    {
        auto &node = asset.nodes[joint];
        node.joint = true;
        node.name = "joint" + std::to_string(joint);
        node.local(0, 0) = 0.8 + 0.2 * joint;
        node.local(1, 1) = 1.1 - 0.1 * joint;
        node.local(0, 1) = 0.1 * joint;
        node.local(0, 3) = 0.05 * joint;
        node.local(1, 3) = -0.04 * joint;
    }
    auto &mesh = asset.meshes[0];
    for(unsigned vertex = 0; vertex < 3; ++vertex)
    {
        mesh.skin.push_back({mesh.influences.size(), 4});
        for(unsigned joint = 0; joint < 4; ++joint)
            mesh.influences.push_back({joint, (joint + 1) * 0.1 + (joint == vertex ? 0.0000005 : 0)});
    }
    mesh.vertexLighting = smLib3d::VertexLighting::PristonEndpoint;
    mesh.lightingVectors.resize(3, {1.125, 0.875, -0.625});
    AddTexture(asset, smLib3d::TextureSemantic::BaseColor, {128, 191, 230, 255});
    AddTexture(asset, smLib3d::TextureSemantic::Normal, {190, 65, 223, 255});
    AddTexture(asset, smLib3d::TextureSemantic::Emissive, {255, 255, 255, 255, 0, 0, 0, 255}, 2);
    asset.materials[0].emissive = {0.5, 0.5, 0.5};
    asset.materials[0].textures.back().uvSet = 1;
    asset.materials[0].textures.back().magFilter = 9728;
    asset.materials[0].textures.back().minFilter = 9728;
    mesh.uvSets.push_back({{0.1, 0}, {1.1, 0}, {0.1, 1}});
    smLib3d::Matrix root;
    root(0, 0) = -1.2; root(1, 1) = 0.8;
    root(0, 3) = 0.2; root(1, 3) = -0.15;
    fixture.constants.environmentSunlight[0] = fixture.constants.environmentSunlight[1] =
        fixture.constants.environmentSunlight[2] = 0.8f;
    for(bool rigid : {false, true})
    for(unsigned mode = 0; mode < 3; ++mode)
    {
        auto candidate = asset;
        if(rigid) { candidate.meshes[0].skin.clear(); candidate.meshes[0].influences.clear(); }
        candidate.materials[0].model = mode == 0 ? smLib3d::MaterialModel::MetallicRoughness : smLib3d::MaterialModel::Priston;
        candidate.meshes[0].vertexLighting = mode == 2 ? smLib3d::VertexLighting::PristonVector :
            smLib3d::VertexLighting::PristonEndpoint;
        candidate.materials[0].alphaMode = smLib3d::AlphaMode::Mask;
        if(mode) candidate.materials[0].textures.resize(1);
        auto model = std::make_shared<const smLib3d::Model>(std::move(candidate));
        for(bool shadow : {false, true})
            CompareDeformationImages(fixture.Draw(model, -1, shadow, false, root),
                fixture.Draw(model, -1, shadow, true, root));
    }
    fixture.constants = saved;

    // A fifth influence must survive the CPU fallback, including its motion.
    auto fallback = Triangle();
    fallback.nodes.resize(5);
    for(auto &node : fallback.nodes) node.joint = true;
    fallback.nodes[4].local(0, 3) = 5;
    auto &fallbackMesh = fallback.meshes[0];
    fallbackMesh.influences = {{0, .2}, {1, .2}, {2, .2}, {3, .2}, {4, .2}};
    fallbackMesh.skin.resize(3, {0, 5});
    auto model = std::make_shared<const smLib3d::Model>(std::move(fallback));
    smLib3d::Pose pose(model);
    ActorFrameMesh source;
    source.InitializeAsset(model, {});
    ModernActorResources resource;
    const POINT3D light{0, 256, 0};
    Require(resource.UpdateAsset(fixture.backend.Device(), fixture.backend.Context(), source, pose, light, 1, 0, nullptr) &&
        !resource.IsSkinned(), "Five influences did not select complete CPU deformation");
    Require(std::abs(source.Vertices()[0].x) < 1e-6, "CPU fallback discarded the fifth influence");
    model = std::make_shared<const smLib3d::Model>(Triangle());
    source.InitializeAsset(model, {});
    pose = smLib3d::Pose(model);
    Require(resource.UpdateAsset(fixture.backend.Device(), fixture.backend.Context(), source, pose, light, 1, 0, nullptr) &&
        resource.IsSkinned(), "Reinitialized topology retained CPU fallback state");
}

void InstanceSnapshots(Fixture &fixture)
{
    auto model = std::make_shared<const smLib3d::Model>(Triangle());
    smLib3d::Pose first(model), second(model);
    ActorFrameMesh mesh;
    mesh.InitializeAsset(model, {});
    mesh.UpdateAssetPose(first);
    ModernActorResources resource;
    Require(Prepared(fixture, [&] { return resource.UpdateDeformed(fixture.backend.Device(), fixture.backend.Context(),
        mesh, 0, &fixture.textures); }), "Native actor resource upload failed");
    auto snapshot = resource.Mesh().CaptureSnapshot();
    std::vector<WorldBatchState> batches;
    for (const auto &batch : mesh.Batches()) batches.push_back(CaptureWorldBatchState(batch, 0));
    const auto bindings = resource.BatchTextures();
    // Per-effect blending is captured with the draw. Reusing the same model
    // for an alpha effect must not change a queued additive effect or shadows.
    WorldFrameResources frames;
    const float anchor[3]{};
    frames.Capture(resource, fixture.textures, fixture.constants, {}, anchor, 0, true,
        false, false, {}, nullptr, BlendMode::Additive);
    frames.Capture(resource, fixture.textures, fixture.constants, {}, anchor, 0, true,
        false, false, {}, nullptr, BlendMode::Alpha);
    Require(frames.Get(0).batches[0].geometry.descriptor.blendMode == BlendMode::Additive &&
        frames.Get(1).batches[0].geometry.descriptor.blendMode == BlendMode::Alpha &&
        resource.Mesh().Batches()[0].descriptor.blendMode == BlendMode::Opaque,
        "Effect blend leaked into another instance or immutable mesh state");
    ShadowFrameResources shadows;
    const auto shadow = shadows.Capture(resource, fixture.textures, 0, BlendMode::Alpha);
    Require(shadows.Get(shadow).batches[0].geometry.descriptor.blendMode == BlendMode::Alpha,
        "Shadow capture lost the effect's submitted blend mode");

    const POINT3D moved{4 * fONE, 0, 0}, angle{};
    second.SetRootTransform(BuildModelTransform(moved, angle));
    mesh.UpdateAssetPose(second);
    Require(Prepared(fixture, [&] { return resource.UpdateDeformed(fixture.backend.Device(), fixture.backend.Context(),
        mesh, 0, &fixture.textures); }), "Second native instance upload failed");
    Require(first.World()[0](0, 3) == 0 && second.World()[0](0, 3) == 4,
        "Instances shared mutable animation storage");
    Require(fixture.backend.BeginFrame(), "Snapshot frame failed");
    fixture.backend.Clear(0, 0, 0, 1);
    fixture.renderer.Draw(fixture.backend.Context(), resource.Mesh(), fixture.constants, {}, batches, true, &bindings);
    Require(Center(fixture.Read()) == 0, "Second instance retained first instance geometry");
    resource.Shutdown();
    mesh.Clear();
    fixture.backend.Clear(0, 0, 0, 1);
    fixture.renderer.Draw(fixture.backend.Context(), *snapshot, fixture.constants, {}, batches, true, &bindings);
    const auto pixel = Center(fixture.Read());
    Require(pixel >= 117 && pixel <= 119, "Captured instance changed after reuse or resource retirement");

    const auto root = BuildModelTransform({3 * fONE, 7 * fONE, -2 * fONE}, {0, ANGLE_90, 0}, 2);
    const auto point = smLib3d::TransformPoint(root, {1, 0, 0});
    Require(std::abs(point.x - 3) < 1e-12 && std::abs(point.y - 7) < 1e-12 && std::abs(point.z) < 1e-12,
        "Game position, scale or yaw changed at native model boundary");
    // Captured game rotation coefficients, in native Y-up row order. Continuous
    // trig agrees at quarter turns but moves remote particle emitters at other angles.
    struct RotationCase { POINT3D angle; int coefficients[9]; };
    const RotationCase rotations[] = {
        {{0, 256, 0}, {236, 0, -97, 0, 256, 0, 97, 0, 236}},
        {{111, 777, 333}, {62, 80, -234, -124, 219, 43, 213, 101, 92}},
        {{3072, 2345, 3901}, {-187, 175, 0, 0, 0, -256, -177, -187, 0}}};
    for (const auto &rotation : rotations)
    {
        const auto transform = BuildModelTransform({}, rotation.angle);
        for (unsigned row = 0; row < 3; ++row)
            for (unsigned column = 0; column < 3; ++column)
                Require(transform(row, column) * fONE == rotation.coefficients[3 * row + column],
                    "Native model root changed the game's rotation precision or axis order");
    }
}
void GroupedShadowSnapshots(Fixture& fixture)
{
    for(bool skinned : {false, true})
    {
        auto asset = Triangle();
        const auto triangle = asset.meshes[0];
        asset.meshes.assign(33, triangle);
        for(unsigned i = 0; i < 16; ++i)
            for(auto& position : asset.meshes[i].positions) position.x += 100;
        auto model = std::make_shared<const smLib3d::Model>(std::move(asset));
        smLib3d::Pose pose(model);
        ActorFrameMesh source;
        source.InitializeAsset(model, {});
        ModernActorResources resource;
        const POINT3D light{};
        const auto update = [&] {
            if(skinned)
                Require(Prepared(fixture, [&] { return resource.UpdateAsset(fixture.backend.Device(), fixture.backend.Context(),
                    source, pose, light, 1, 0, &fixture.textures); }), "Grouped actor preparation failed");
            else
            {
                source.UpdateAssetPose(pose);
                Require(Prepared(fixture, [&] { return resource.UpdateDeformed(fixture.backend.Device(),
                    fixture.backend.Context(), source, 0, &fixture.textures); }), "Grouped deformed preparation failed");
            }
        };
        update();
        ShadowFrameResources frames;
        const auto slot = frames.Capture(resource, fixture.textures, 0, BlendMode::Opaque);
        const auto& snapshot = frames.Get(slot);
        Require(snapshot.groups.size() == 3 && snapshot.groups[0].minimum[0] > 90 &&
            snapshot.groups[1].minimum[0] < 0, "Snapshot lost contiguous group bounds");
        std::vector<float> palette;
        if(skinned) palette.assign(resource.PaletteData(), resource.PaletteData() + resource.BoneCount() * kSkinningPaletteFloats);
        smLib3d::Matrix root;
        root(0, 3) = 400;
        pose.SetRootTransform(root);
        update();
        resource.Shutdown();
        source.Clear();
        // Replay must use captured bounds and buffers after source reuse/retirement.
        ModernShadowMap map;
        Require(map.Initialize(fixture.backend.Device(), Fixture::size), "Grouped depth target failed");
        smLib3d::Image reference;
        std::uint64_t referenceDraws = 0;
        for(bool grouped : {false, true})
        {
            Require(fixture.backend.BeginFrame(), "Grouped snapshot frame failed");
            fixture.renderer.ResetStatistics();
            map.BeginCascade(fixture.backend.Context(), 0);
            if(skinned)
                fixture.renderer.DrawSkinnedShadow(fixture.backend.Context(), *snapshot.skinnedGeometry,
                    snapshot.batches, palette.data(), static_cast<int>(palette.size() / kSkinningPaletteFloats),
                    fixture.constants, &snapshot.textures, 0, grouped ? &snapshot.groups : nullptr);
            else
                fixture.renderer.DrawShadow(fixture.backend.Context(), snapshot.mesh, fixture.constants,
                    snapshot.batches, &snapshot.textures, grouped ? &snapshot.groups : nullptr);
            map.EndCascades(fixture.backend.Context());
            const auto image = fixture.ReadDepth(map);
            Require(Center(image) < 250, "Grouped snapshot omitted the retained caster");
            if(!grouped)
            {
                reference = image;
                referenceDraws = fixture.renderer.Statistics().shadowDraws;
            }
            else Require(reference.rgba == image.rgba &&
                referenceDraws == fixture.renderer.Statistics().shadowDraws,
                "Grouped replay changed depth pixels or draw commands");
        }
        frames.Clear();
        Require(snapshot.groups.empty(), "Cleared snapshot retained stale group bounds");
        source.InitializeAsset(std::make_shared<const smLib3d::Model>(Triangle()), {});
        Require(Prepared(fixture, [&] { return resource.UpdateDeformed(fixture.backend.Device(), fixture.backend.Context(),
            source, 0, &fixture.textures); }), "Small shadow resource preparation failed");
        Require(frames.Capture(resource, fixture.textures, 0) == slot && frames.Get(slot).groups.empty(),
            "Reused small snapshot inherited another model's culling groups");
    }
}
void ShadowPassReplay(Fixture& fixture)
{
    // Separate quadrants expose any binding kept from the previous submission.
    const auto oldAlphaRef = fixture.constants.alphaRef;
    fixture.constants.alphaRef = 0.5f;
    ShadowFrameResources frames;
    std::vector<std::size_t> slots;
    std::vector<std::vector<float>> palettes;
    std::vector<StageShaderConstants> constants;
    for(unsigned caster = 0; caster < 4; ++caster)
    {
        const bool priston = caster & 1, skinned = caster & 2;
        auto mixed = Triangle();
        mixed.materials[0].baseColor = {1, 1, 1, 1};
        mixed.materials[0].alphaMode = smLib3d::AlphaMode::Mask;
        mixed.materials[0].opacityMap = true;
        if(priston) mixed.materials[0].model = smLib3d::MaterialModel::Priston;
        AddTexture(mixed, smLib3d::TextureSemantic::BaseColor, {255, 255, 255, 0});
        mixed.textures[0].alphaCoverage = true;
        mixed.materials.push_back(mixed.materials[0]);
        mixed.materials[1].alphaMode = smLib3d::AlphaMode::Opaque;
        mixed.materials[1].opacityMap = false;
        mixed.textures.push_back(mixed.textures[0]);
        mixed.textures[1].encodedImage = smLib3d::EncodePng({1, 1, {255, 255, 255, 255}});
        mixed.textures[1].alphaCoverage = false;
        mixed.materials[1].textures[0].texture = 1;
        auto triangle = mixed.meshes[0];
        triangle.positions = {{-0.4, -0.4, 0}, {0.4, -0.4, 0}, {-0.4, 0.4, 0}};
        mixed.meshes.assign(4, triangle);
        const double depths[]{0.1, 0.6, 0.2, 0.4};
        for(unsigned i = 0; i < 4; ++i)
        {
            mixed.meshes[i].primitives[0].material = i % 2;
            for(auto& position : mixed.meshes[i].positions) position.z = depths[i];
        }
        const auto model = std::make_shared<const smLib3d::Model>(std::move(mixed));
        smLib3d::Pose pose(model);
        smLib3d::Matrix root;
        root(0, 3) = caster & 1 ? 0.5 : -0.5;
        root(1, 3) = caster & 2 ? 0.5 : -0.5;
        pose.SetRootTransform(root);
        ActorFrameMesh source;
        source.InitializeAsset(model, {});
        ModernActorResources resource;
        auto state = fixture.constants;
        if(skinned)
        {
            Require(Prepared(fixture, [&] { return resource.UpdateAsset(fixture.backend.Device(), fixture.backend.Context(),
                source, pose, {}, 1, 0, &fixture.textures); }) && resource.IsSkinned(), "Pass caster skinning failed");
            palettes.emplace_back(resource.PaletteData(), resource.PaletteData() + resource.BoneCount() * kSkinningPaletteFloats);
            std::copy_n(resource.SkinningParameters().origin, 4, state.actorOrigin);
        }
        else
        {
            source.UpdateAssetPose(pose);
            Require(Prepared(fixture, [&] { return resource.UpdateDeformed(fixture.backend.Device(),
                fixture.backend.Context(), source, 0, &fixture.textures); }), "Pass caster deformation failed");
            palettes.emplace_back();
        }
        slots.push_back(frames.Capture(resource, fixture.textures, 0));
        constants.push_back(state);
        resource.Shutdown();
    }
    const auto draw = [&](unsigned caster, std::uint64_t revision)
    {
        const auto& snapshot = frames.Get(slots[caster]);
        if(snapshot.skinnedGeometry)
            fixture.renderer.DrawSkinnedShadow(fixture.backend.Context(), *snapshot.skinnedGeometry,
                snapshot.batches, palettes[caster].data(), static_cast<int>(palettes[caster].size() / kSkinningPaletteFloats),
                constants[caster], &snapshot.textures, revision ? revision + caster : 0, &snapshot.groups);
        else
            fixture.renderer.DrawShadow(fixture.backend.Context(), snapshot.mesh, constants[caster],
                snapshot.batches, &snapshot.textures, &snapshot.groups);
    };
    auto opaque = Triangle();
    opaque.materials[0].baseColor = {1, 1, 1, 1};
    const auto colorReference = fixture.Draw(opaque, false).rgba;
    ModernShadowMap map;
    Require(map.Initialize(fixture.backend.Device(), Fixture::size), "Pass depth target failed");
    Require(fixture.backend.BeginFrame(), "Standalone shadow frame failed");
    fixture.renderer.ResetStatistics();
    map.BeginCascade(fixture.backend.Context(), 0);
    for(unsigned caster = 0; caster < 4; ++caster) draw(caster, 0);
    map.EndCascades(fixture.backend.Context());
    const auto reference = fixture.ReadDepth(map);
    const auto referenceDraws = fixture.renderer.Statistics().shadowDraws;
    for(unsigned quadrant = 0; quadrant < 4; ++quadrant)
    {
        // Center row: inside the triangle for both readback row orders.
        const unsigned x = Fixture::size * (quadrant & 1 ? 3 : 1) / 4 - Fixture::size / 20;
        const unsigned y = Fixture::size * (quadrant & 2 ? 1 : 3) / 4;
        const auto value = reference.rgba[(y * Fixture::size + x) * 4];
        Require(value >= 100 && value <= 104, "Standalone casters lost their opaque depth or mask");
    }
    for(std::uint64_t revision : {std::uint64_t{0}, std::uint64_t{1u << 20}})
    {
        fixture.renderer.BeginFrame();
        Require(fixture.backend.BeginFrame(), "Shadow pass frame failed");
        fixture.renderer.ResetStatistics();
        map.BeginCascade(fixture.backend.Context(), 1);
        fixture.renderer.BeginShadowPass(*fixture.backend.Context());
        for(unsigned caster = 0; caster < 4; ++caster) draw(caster, revision);
        map.BeginCascade(fixture.backend.Context(), 0);
        for(unsigned caster = 0; caster < 4; ++caster) draw(caster, revision);
        fixture.renderer.EndShadowPass(fixture.backend.Context());
        map.EndCascades(fixture.backend.Context());
        Require(fixture.ReadDepth(map).rgba == reference.rgba &&
            fixture.renderer.Statistics().shadowDraws == 2 * referenceDraws,
            "Shadow pass bindings changed depth pixels or draw commands");
        Require(fixture.Draw(opaque, false).rgba == colorReference,
            "Shadow pass leaked pipeline state into color rendering");
    }
    fixture.constants.alphaRef = oldAlphaRef;
}
void ProceduralSnapshots(Fixture &fixture)
{
    auto quad = Triangle();
    quad.materials[0].baseColor = {1, 1, 1, 1};
    quad.meshes[0].positions = {{-1, -1, 0.5}, {1, -1, 0.5}, {-1, 1, 0.5}, {1, 1, 0.5}};
    quad.meshes[0].normals.resize(4, {0, 0, -1});
    quad.meshes[0].tangents.resize(4, {1, 0, 0, -1});
    quad.meshes[0].uvSets = {{{0, 0}, {1, 0}, {0, 1}, {1, 1}}};
    quad.meshes[0].indices = {0, 1, 2, 2, 1, 3};
    quad.meshes[0].primitives[0].indexCount = 6;
    AddTexture(quad, smLib3d::TextureSemantic::BaseColor, {0, 200, 0, 255});
    auto triangle = Triangle();
    triangle.materials[0].baseColor = {1, 1, 1, 1};
    AddTexture(triangle, smLib3d::TextureSemantic::BaseColor, {200, 0, 0, 255});
    ActorFrameMesh source, scratch;
    ModernActorResources resource;
    WorldFrameResources frames;
    const float anchor[3]{};
    smLib3d::Matrix transform;
    transform(0, 0) = 0.5;
    transform(1, 1) = 0.5;
    for (unsigned draw = 0; draw < 3; ++draw)
    {
        if (draw == 2) triangle.meshes[0].indices = {0, 0, 0};
        source.InitializeAsset(std::make_shared<const smLib3d::Model>(draw == 0 ? quad : triangle), {});
        Require(scratch.UpdateTransformed(source, transform), "Procedural transform failed");
        Require(source.Vertices()[0].x == -1 && scratch.Vertices()[0].x == -0.5f &&
            scratch.Vertices()[0].nz == -1 && scratch.Vertices()[0].tangent[0] == 1,
            "Procedural transform mutated its source or damaged normals/tangents");
        Require(Prepared(fixture, [&] { return resource.UpdateDynamic(fixture.backend.Device(), fixture.backend.Context(),
            scratch, 0, &fixture.textures); }), "Procedural topology/material replacement failed");
        frames.Capture(resource, fixture.textures, fixture.constants, {}, anchor, 0, true);
    }
    source.Clear();
    scratch.Clear();
    resource.Shutdown();
    for (unsigned draw = 0; draw < 3; ++draw)
    {
        Require(fixture.backend.BeginFrame(), "Procedural replay frame failed");
        fixture.backend.Clear(0, 0, 0, 1);
        const auto &frame = frames.Get(draw);
        fixture.renderer.Draw(fixture.backend.Context(), frame.mesh, frame.constants, {}, frame.batches, true, &frame.textures);
        const auto image = fixture.Read();
        Require(draw == 0 ? Center(image, 1) >= 198 && Center(image, 0) <= 2 :
            draw == 1 ? Center(image, 0) >= 198 && Center(image, 1) <= 2 :
            Center(image, 0) == 0 && Center(image, 1) == 0,
            "Procedural replay retained another submission's topology or material");
    }
}
void PaletteReplay(Fixture &fixture)
{
    auto asset = Triangle();
    asset.meshes[0].positions = {{-0.8, -0.8, 0.5}, {0.8, -0.8, 0.5}, {0, 0.8, 0.5}};
    auto model = std::make_shared<const smLib3d::Model>(std::move(asset));
    smLib3d::Pose pose(model);
    ActorFrameMesh source;
    source.InitializeAsset(model, {});
    ModernActorResources resource;
    WorldFrameResources frames;
    ShadowFrameResources shadows;
    const float anchor[3]{};
    for(unsigned index = 0; index < 2; ++index)
    {
        smLib3d::Matrix root;
        root(0, 3) = index * 0.6;
        root(2, 3) = index * 0.1;
        pose.SetRootTransform(root);
        Require(Prepared(fixture, [&] { return resource.UpdateAsset(fixture.backend.Device(), fixture.backend.Context(),
            source, pose, {0, 256, 0}, 1, 0, &fixture.textures); }), "Palette fixture upload failed");
        frames.Capture(resource, fixture.textures, fixture.constants, {}, anchor, 0, true);
        shadows.Capture(resource, fixture.textures, 0);
        Require(frames.Get(index).poseRevision == resource.PoseRevision(), "Color snapshot lost pose identity");
    }
    resource.Shutdown();
    const auto a = frames.Get(0).poseRevision, b = frames.Get(1).poseRevision;
    Require(a && b && a != b, "Independent poses shared a palette identity");
    ModernShadowMap map;
    Require(map.Initialize(fixture.backend.Device(), Fixture::size), "Palette shadow target failed");
    const auto color = [&](ModernStageRenderer& renderer, unsigned index, std::uint64_t revision)
    {
        const auto& frame = frames.Get(index);
        Require(fixture.backend.BeginFrame(), "Palette replay frame failed");
        fixture.backend.Clear(0, 0, 0, 1);
        renderer.ResetStatistics();
        renderer.DrawSkinned(fixture.backend.Context(), *frame.skinnedGeometry, frame.batches,
            frame.palette.data(), static_cast<int>(frame.palette.size() / kSkinningPaletteFloats),
            frame.constants, {}, anchor, true, &frame.textures, revision);
        return fixture.Read().rgba;
    };
    const auto depth = [&](unsigned index, std::uint64_t revision, unsigned cascade)
    {
        const auto& frame = frames.Get(index);
        const auto& shadow = shadows.Get(index);
        fixture.renderer.ResetStatistics();
        map.BeginCascade(fixture.backend.Context(), cascade);
        fixture.renderer.DrawSkinnedShadow(fixture.backend.Context(), *shadow.skinnedGeometry, shadow.batches,
            frame.palette.data(), static_cast<int>(frame.palette.size() / kSkinningPaletteFloats), frame.constants,
            &shadow.textures, revision);
        map.EndCascades(fixture.backend.Context());
        return fixture.ReadDepth(map).rgba;
    };
    fixture.renderer.BeginFrame();
    const auto referenceA = color(fixture.renderer, 0, 0), referenceB = color(fixture.renderer, 1, 0);
    const auto referenceDepthA = depth(0, 0, 0), referenceDepthB = depth(1, 0, 0);
    Require(referenceA != referenceB && referenceDepthA != referenceDepthB,
        "Palette fixture does not distinguish poses");

    // A context uploads a pose's palette once (its normals' transform comes from it in the shader) and every later
    // pass of that context binds the same upload: shadow first, then colour, another pose, other cascades.
    Require(depth(0, a, 0) == referenceDepthA, "First cached shadow changed depth");
    Require(fixture.renderer.Statistics().actorPaletteUpdates == 1, "Initial palette upload missing");
    Require(color(fixture.renderer, 1, b) == referenceB, "Second pose retained first palette");
    Require(fixture.renderer.Statistics().actorPaletteUpdates == 1, "A new pose did not upload its palette alone");
    Require(color(fixture.renderer, 0, a) == referenceA, "A/B/A replay changed geometry");
    Require(fixture.renderer.Statistics().actorPaletteUpdates == 0, "Color replay reuploaded a cached palette");
    Require(depth(1, b, 0) == referenceDepthB, "Color-to-shadow replay changed geometry");
    Require(fixture.renderer.Statistics().actorPaletteUpdates == 0, "Shadow replay reuploaded a cached palette");
    for(unsigned cascade = 1; cascade < kDirectionalShadowCascadeCount; ++cascade)
    {
        depth(0, a, cascade);
        Require(fixture.renderer.Statistics().actorPaletteUpdates == 0, "Another cascade reuploaded the palette");
    }

    // Another renderer binds the same storage binding; each keeps its own uploads.
    ModernStageRenderer other;
    Require(other.Initialize(fixture.backend.Device()), "Second palette renderer failed");
    Require(color(other, 1, b) == referenceB && color(fixture.renderer, 0, a) == referenceA,
        "Cached palette was not rebound after another renderer");
    Require(fixture.renderer.Statistics().actorPaletteUpdates == 0, "Rebinding forced a palette upload");
    other.Shutdown();

    // Many poses in one frame: no capacity drops or corrupts one, each new pose uploads once, and a pose without a
    // revision (bytes not promised immutable) uploads every time.
    const auto highRevision = std::max(a, b) + 400;
    for(std::uint64_t pose = 0; pose < 300; ++pose)
        Require(depth(0, highRevision - pose, 0) == referenceDepthA, "A palette among many changed depth");
    Require(color(fixture.renderer, 1, b) == referenceB, "Many palettes dropped or corrupted another pose");
    Require(fixture.renderer.Statistics().actorPaletteUpdates == 0, "Many palettes evicted a cached pose");
    Require(depth(0, highRevision, 0) == referenceDepthA && fixture.renderer.Statistics().actorPaletteUpdates == 0,
        "A cached pose among many was uploaded again");
    Require(depth(0, 0, 0) == referenceDepthA && fixture.renderer.Statistics().actorPaletteUpdates == 1 &&
        depth(0, 0, 0) == referenceDepthA && fixture.renderer.Statistics().actorPaletteUpdates == 1,
        "A palette without a revision was reused");
    // The frame's palettes: every pose uploaded once in one allocation before recording; each pass then binds its
    // range without uploading, and a pose the frame did not list still uploads through its context.
    const auto frameA = highRevision + 1000, frameB = highRevision + 1001;
    const int bones = static_cast<int>(frames.Get(0).palette.size() / kSkinningPaletteFloats);
    fixture.renderer.ResetStatistics();
    fixture.renderer.UploadFramePalettes(*fixture.backend.Context(),
        {{frameA, frames.Get(0).palette.data(), bones}, {frameB, frames.Get(1).palette.data(), bones},
         {frameA, frames.Get(0).palette.data(), bones}});
    Require(fixture.renderer.Statistics().actorPaletteUpdates == 2, "The frame's palettes were not uploaded once each");
    Require(color(fixture.renderer, 0, frameA) == referenceA && fixture.renderer.Statistics().actorPaletteUpdates == 0 &&
        depth(1, frameB, 0) == referenceDepthB && fixture.renderer.Statistics().actorPaletteUpdates == 0,
        "A pose of the frame's palettes was uploaded again or drew wrongly");
    Require(depth(0, frameB + 1, 0) == referenceDepthA && fixture.renderer.Statistics().actorPaletteUpdates == 1,
        "A pose outside the frame's palettes did not upload through its context");
    fixture.renderer.Shutdown();
    Require(fixture.renderer.Initialize(fixture.backend.Device()), "Palette renderer recreation failed");
    Require(color(fixture.renderer, 0, a) == referenceA, "Recreated renderer retained destroyed buffer state");
    Require(fixture.renderer.Statistics().actorPaletteUpdates == 1, "Recreated renderer skipped upload");
}
// Seen from the left, a recessed surface shows texels further right: a flat
// full-depth height map moves the centre from the red texel to the blue one.
void Parallax(Fixture &fixture)
{
    const auto saved = fixture.constants;
    fixture.constants.cameraPosition[0] = -2;
    auto asset = Triangle();
    asset.materials[0].baseColor = {1, 1, 1, 1};
    for (auto &uv : asset.meshes[0].uvSets[0]) uv.x -= 0.25;
    AddTexture(asset, smLib3d::TextureSemantic::BaseColor, {255, 0, 0, 255, 0, 0, 255, 255}, 2);
    asset.materials[0].textures[0].magFilter = asset.materials[0].textures[0].minFilter = 9728;
    const auto color = [&](const smLib3d::Asset &source, bool gpu) {
        const auto image = fixture.Draw(std::make_shared<const smLib3d::Model>(source), -1, false, gpu);
        return Center(image, 0) > 250 && Center(image, 2) < 5 ? 'r' : Center(image, 2) > 250 && Center(image, 0) < 5 ? 'b' : '?';
    };
    for (bool gpu : {false, true})
        Require(color(asset, gpu) == 'r', "Parallax fixture does not start on the red texel");
    auto deep = asset;
    AddTexture(deep, smLib3d::TextureSemantic::Height, {0, 0, 0, 255});
    deep.materials[0].heightScale = 0.4;
    auto flat = deep;
    flat.textures.back().encodedImage = [] {
        smLib3d::Image image; image.width = image.height = 1; image.rgba = {255, 255, 255, 255};
        return smLib3d::EncodePng(image);
    }();
    auto channel = deep;
    channel.textures.back().encodedImage = [] {
        smLib3d::Image image; image.width = image.height = 1; image.rgba = {255, 0, 255, 255};
        return smLib3d::EncodePng(image);
    }();
    channel.materials[0].textures.back().channel = 1;
    for (bool gpu : {false, true})
    {
        Require(color(deep, gpu) == 'b', "A full-depth height map did not displace the base color along the view");
        Require(color(flat, gpu) == 'r', "A height map at the surface displaced the base color");
        Require(color(channel, gpu) == 'b', "The height map channel selection was lost");
    }
    fixture.constants = saved;
}
// Layers of a physically based material under one directional light, without
// ambient: a clearcoat reflects the light head-on (its map scales it), a sheen
// reflects grazing light, diffuse transmission passes light from behind and
// subsurface scattering carries its colour past the terminator.
void MaterialLayers(Fixture &fixture)
{
    const auto saved = fixture.constants;
    std::fill_n(fixture.constants.environmentAmbient, 3, 0.0f);
    std::fill_n(fixture.constants.environmentSunlight, 3, 1.0f);
    const auto sun = [&](float x, float y, float z) {
        const float length = std::sqrt(x * x + y * y + z * z);
        fixture.constants.environmentToSun[0] = x / length;
        fixture.constants.environmentToSun[1] = y / length;
        fixture.constants.environmentToSun[2] = z / length;
    };
    auto plain = Triangle();
    plain.materials[0].model = smLib3d::MaterialModel::MetallicRoughness;
    plain.materials[0].baseColor = {0.5, 0.5, 0.5, 1};
    plain.materials[0].roughness = 0.6;
    const auto draw = [&](const smLib3d::Asset &asset, unsigned channel = 1) { return int(Center(fixture.Draw(asset), channel)); };

    sun(0, 0, -1);
    auto coated = plain;
    coated.materials[0].layers.clearcoat = 1;
    coated.materials[0].layers.clearcoatRoughness = 0.1;
    const int head = draw(plain), coat = draw(coated);
    auto masked = coated;
    AddTexture(masked, smLib3d::TextureSemantic::Clearcoat, {0, 0, 0, 255});
    const int maskedCoat = draw(masked);

    sun(1, 0, -0.15f);
    auto sheened = plain;
    sheened.materials[0].layers.sheenColor = {1, 1, 1};
    sheened.materials[0].layers.sheenRoughness = 1;
    const int grazing = draw(plain), sheen = draw(sheened);

    sun(0, 0, 1);
    auto translucent = plain;
    translucent.materials[0].layers.diffuseTransmission = 1;
    translucent.materials[0].layers.diffuseTransmissionColor = {1, 1, 1};
    const int behind = draw(plain), through = draw(translucent);

    sun(1, 0, 0);
    auto skin = plain;
    skin.materials[0].layers.subsurface = {0.6, 0.1, 0.05};
    const int terminatorRed = draw(skin, 0), terminatorGreen = draw(skin, 1), plainRed = draw(plain, 0);
    std::printf("Material layers: head-on %d coat %d masked %d; grazing %d sheen %d; behind %d through %d; "
        "terminator red %d (plain %d) green %d\n", head, coat, maskedCoat, grazing, sheen, behind, through,
        terminatorRed, plainRed, terminatorGreen);
    Require(coat > head + 20, "A clearcoat did not reflect the light head-on");
    Require(std::abs(maskedCoat - head) <= 3, "A zero clearcoat map left the coat");
    Require(sheen > grazing + 10, "A sheen did not reflect grazing light");
    Require(behind <= 3 && through > 40, "Diffuse transmission did not pass light from behind");
    Require(terminatorRed > plainRed + 15 && terminatorRed > terminatorGreen + 15,
        "Subsurface scattering did not carry its colour past the terminator");

    // Layer maps take free stages (never the base colour's); a material
    // without one is refused.
    auto crowded = plain;
    for (const auto semantic : {smLib3d::TextureSemantic::Normal,
        smLib3d::TextureSemantic::Roughness, smLib3d::TextureSemantic::Metallic, smLib3d::TextureSemantic::Occlusion,
        smLib3d::TextureSemantic::Emissive, smLib3d::TextureSemantic::Lightmap, smLib3d::TextureSemantic::Clearcoat,
        smLib3d::TextureSemantic::SheenColor})
        AddTexture(crowded, semantic, {255, 255, 255, 255});
    bool refused = false;
    try { fixture.Draw(crowded); }
    catch (const smLib3d::Error &error)
    {
        refused = std::string(error.what()).find("exceed its free texture stages") != std::string::npos;
    }
    Require(refused, "Layer maps beyond the free stages were accepted");
    fixture.constants = saved;
}
void Materials(Fixture &fixture)
{
    // The core physically based program draws a material without layers or parallax as the whole program does: a
    // clearcoat too faint to show takes the whole program.
    {
        auto lit = Triangle();
        auto &material = lit.materials[0];
        material.model = smLib3d::MaterialModel::MetallicRoughness;
        material.baseColor = {1, 1, 1, 1};
        material.metallic = 0.25;
        material.roughness = 0.45;
        AddTexture(lit, smLib3d::TextureSemantic::BaseColor,
            {230, 40, 20, 255, 20, 200, 60, 255, 30, 60, 220, 255, 240, 240, 240, 255}, 4);
        const auto core = fixture.Draw(std::make_shared<const smLib3d::Model>(lit));
        lit.materials[0].layers.clearcoat = 1e-6;
        const auto whole = fixture.Draw(std::make_shared<const smLib3d::Model>(std::move(lit)));
        unsigned largest = 0, litPixels = 0;
        for(std::size_t i = 0; i < core.rgba.size(); i += 4)
        {
            for(unsigned channel = 0; channel < 3; ++channel)
                largest = std::max<unsigned>(largest, std::abs(core.rgba[i + channel] - whole.rgba[i + channel]));
            litPixels += core.rgba[i] + core.rgba[i + 1] + core.rgba[i + 2] > 30;
        }
        Require(litPixels > core.rgba.size() / 16 && largest <= 2,
            "the core physically based program shaded a plain material differently");
    }
    auto asset = Triangle();
    // Adjacent draws share texture bytes but change sampler policy. Include
    // returning from native samplers to texture-owned Priston sampling, then
    // restoring a native sampler within the same static/skinned submission.
    {
        auto tiles = Triangle();
        tiles.materials[0].baseColor = {1, 1, 1, 1};
        AddTexture(tiles, smLib3d::TextureSemantic::BaseColor,
            {255, 0, 0, 255, 0, 0, 255, 255}, 2);
        tiles.materials.resize(4, tiles.materials[0]);
        tiles.meshes.resize(4, tiles.meshes[0]);
        for(unsigned tile = 0; tile < 4; ++tile)
        {
            auto& material = tiles.materials[tile];
            material.textures[0].wrapS = tile == 1 ? 10497 : 33071;
            material.textures[0].minFilter = material.textures[0].magFilter = 9728;
            if(tile == 2) material.model = smLib3d::MaterialModel::Priston;
            auto& mesh = tiles.meshes[tile];
            const double left = -1.0 + tile * 0.5;
            mesh.positions = {{left, -1, 0.5}, {left + 0.5, -1, 0.5},
                {left + 0.5, 1, 0.5}, {left, 1, 0.5}};
            mesh.normals.resize(4, {0, 0, -1});
            mesh.tangents.resize(4, {1, 0, 0, -1});
            // Exact wrapped texel center also works with Priston's linear
            // texture-owned filter; 1.2 would interpolate the red/blue seam.
            mesh.uvSets = {std::vector<smLib3d::Vec2f>(4, {1.25, 0.5})};
            mesh.indices = {0, 1, 2, 0, 2, 3};
            mesh.primitives = {{0, 6, tile}};
        }
        const auto model = std::make_shared<const smLib3d::Model>(std::move(tiles));
        for(bool gpu : {false, true})
        {
            const auto image = fixture.Draw(model, -1, false, gpu);
            for(unsigned tile = 0; tile < 4; ++tile)
            {
                const auto pixel = ((image.height / 2) * image.width +
                    (tile * 2 + 1) * image.width / 8) * 4;
                const bool red = tile == 1 || tile == 2;
                const bool matches = image.rgba[pixel + (red ? 0 : 2)] > 100 &&
                    image.rgba[pixel + (red ? 2 : 0)] < 5;
                if(!matches)
                    std::fprintf(stderr, "Sampler tile %u (GPU=%d): RGBA=%u,%u,%u,%u\n",
                        tile, gpu, image.rgba[pixel], image.rgba[pixel + 1], image.rgba[pixel + 2], image.rgba[pixel + 3]);
                Require(matches,
                    "Adjacent native/Priston batches retained another material's sampler");
            }
        }
    }
    // One depth submission alternates discarded masks and opaque casters.
    // Check both CPU-deformed and GPU-skinned paths: a shader binding retained
    // from an opaque range must not turn the next cutout into a solid surface.
    for(bool priston : {false, true})
    {
        auto mixed = Triangle();
        mixed.materials[0].baseColor = {1, 1, 1, 1};
        mixed.materials[0].alphaMode = smLib3d::AlphaMode::Mask;
        mixed.materials[0].opacityMap = true;
        if(priston) mixed.materials[0].model = smLib3d::MaterialModel::Priston;
        AddTexture(mixed, smLib3d::TextureSemantic::BaseColor, {255, 255, 255, 0});
        mixed.textures[0].alphaCoverage = true;
        mixed.materials.push_back(mixed.materials[0]);
        mixed.materials[1].alphaMode = smLib3d::AlphaMode::Opaque;
        mixed.materials[1].opacityMap = false;
        mixed.textures.push_back(mixed.textures[0]);
        mixed.textures[1].encodedImage = smLib3d::EncodePng({1, 1, {255, 255, 255, 255}});
        mixed.textures[1].alphaCoverage = false;
        mixed.materials[1].textures[0].texture = 1;
        const auto triangle = mixed.meshes[0];
        mixed.meshes.assign(4, triangle);
        const double depths[]{0.1, 0.6, 0.2, 0.4};
        for(unsigned i = 0; i < 4; ++i)
        {
            mixed.meshes[i].primitives[0].material = i % 2;
            for(auto& p : mixed.meshes[i].positions) p.z = depths[i];
        }
        auto reference = mixed;
        reference.meshes = {mixed.meshes.back()};
        const auto oldAlphaRef = fixture.constants.alphaRef;
        fixture.constants.alphaRef = 0.5f;
        const auto model = std::make_shared<const smLib3d::Model>(std::move(mixed));
        const auto expected = std::make_shared<const smLib3d::Model>(std::move(reference));
        for(bool gpu : {false, true})
            Require(fixture.Draw(model, -1, true, gpu).rgba == fixture.Draw(expected, -1, true, gpu).rgba,
                "Opaque/masked depth ranges changed the visible shadow silhouette");
        fixture.constants.alphaRef = oldAlphaRef;
    }
    {
        auto layers = asset;
        layers.materials[0].model = smLib3d::MaterialModel::Priston;
        AddTexture(layers, smLib3d::TextureSemantic::BaseColor, {200, 0, 0, 255});
        AddTexture(layers, smLib3d::TextureSemantic::Layer, {0, 200, 0, 128});
        layers.textures[1].alphaCoverage = true;
        const auto image = fixture.Draw(layers);
        Require(Center(image, 0) >= 97 && Center(image, 0) <= 102 &&
            Center(image, 1) >= 98 && Center(image, 1) <= 102,
            "Native Priston opacity layer was multiplied into its base instead of alpha composited");
        layers.materials[0].textures.resize(1);
        layers.textures[0].alphaCoverage = true;
        layers.textures[0].encodedImage = smLib3d::EncodePng({1, 1, {200, 0, 0, 0}});
        fixture.constants.alphaRef = 0.5f;
        Require(Center(fixture.Draw(layers)) == 0, "Native base coverage was not alpha tested");
        Require(Center(fixture.Draw(layers, true)) == 255, "Native base coverage cast a solid shadow");
        fixture.constants.alphaRef = 0;
    }
    auto value = Center(fixture.Draw(asset));
    Require(value >= 117 && value <= 119, "Untextured linear base color was not encoded exactly once");
    Require(Center(fixture.Draw(asset, true)) < 130, "Untextured native material did not cast a shadow");
    asset.materials[0].alphaMode = smLib3d::AlphaMode::Source;
    asset.materials[0].blend = smLib3d::BlendMode::Alpha;
    asset.materials[0].baseColor.w = 0.5;
    Require(Center(fixture.Draw(asset, true)) == 255, "Source alpha blend incorrectly wrote shadow depth");
    value = Center(fixture.Draw(asset));
    Require(value >= 58 && value <= 60, "Source alpha blend did not resolve to native blending");
    asset.materials[0].alphaMode = smLib3d::AlphaMode::Opaque;
    Require(Center(fixture.Draw(asset)) >= 117, "Explicit opaque policy retained source blend state");
    asset.materials[0].baseColor = {1, 1, 1, 1};
    AddTexture(asset, smLib3d::TextureSemantic::BaseColor, {128, 128, 128, 255});
    value = Center(fixture.Draw(asset));
    Require(value >= 127 && value <= 129, "sRGB texture changed brightness in unlit material");
    asset.materials[0].alphaMode = smLib3d::AlphaMode::Mask;
    asset.materials[0].baseColor.w = 0.2;
    Require(Center(fixture.Draw(asset)) == 0, "Mask failed to apply base factor alpha");
    Require(Center(fixture.Draw(asset, true)) == 255, "Shadow mask ignored base factor alpha");
    asset.materials[0].alphaCutoff = 0.1;
    Require(Center(fixture.Draw(asset)) > 120, "Mask did not respect authored cutoff");
    Require(Center(fixture.Draw(asset, true)) < 130, "Shadow mask changed authored cutoff");
    asset.meshes[0].colors.resize(3, {1, 1, 1, 0.1});
    Require(Center(fixture.Draw(asset, true)) == 255, "Shadow mask ignored vertex alpha");
    asset.meshes[0].colors.clear();
    asset = Triangle();
    asset.materials[0].baseColor = {1, 1, 1, 1};
    for (auto &uv : asset.meshes[0].uvSets[0]) uv = {1.2, 0.5};
    AddTexture(asset, smLib3d::TextureSemantic::BaseColor, {255, 0, 0, 255, 0, 0, 255, 255}, 2);
    auto &binding = asset.materials[0].textures[0];
    binding.magFilter = binding.minFilter = 9728;
    auto image = fixture.Draw(asset);
    Require(Center(image, 0) > 250 && Center(image, 2) < 2, "Repeat/nearest sampler was lost");
    binding.wrapS = 33071;
    image = fixture.Draw(asset);
    Require(Center(image, 0) < 2 && Center(image, 2) > 250, "Clamp sampler shared repeat state");

    asset = Triangle();
    asset.materials[0].model = smLib3d::MaterialModel::MetallicRoughness;
    fixture.constants.environmentAmbient[0] = fixture.constants.environmentAmbient[1] = fixture.constants.environmentAmbient[2] = 0;
    fixture.constants.environmentSunlight[0] = fixture.constants.environmentSunlight[1] = fixture.constants.environmentSunlight[2] = 1;
    const auto lit = Center(fixture.Draw(asset));
    Require(lit > 50, "Directional PBR lighting missing");
    AddTexture(asset, smLib3d::TextureSemantic::Normal, {255, 128, 128, 255});
    const auto tilted = Center(fixture.Draw(asset));
    Require(tilted + 40 < lit, "Normal map did not change directional incidence");
    asset.materials[0].normalScale = 0;
    AddTexture(asset, smLib3d::TextureSemantic::Metallic, {0, 255, 0, 255});
    asset.materials[0].metallic = 1;
    asset.materials[0].textures.back().channel = 1;
    const auto metal = Center(fixture.Draw(asset));
    asset.materials[0].textures.back().channel = 0;
    const auto dielectric = Center(fixture.Draw(asset));
    Require(std::abs(int(metal) - int(dielectric)) > 15, "Metallic map channel selection was lost");
    Parallax(fixture);
    MaterialLayers(fixture);
}
void MissingPristonTextures(Fixture &fixture)
{
    auto asset = Triangle();
    asset.materials[0].model = smLib3d::MaterialModel::Priston;
    asset.materials[0].baseColor = {1, 1, 1, 1};
    for (unsigned variant = 0; variant < 5; ++variant)
    {
        auto missing = asset;
        if (variant)
        {
            missing.textures.resize(1);
            missing.textures[0].path = variant == 1 ? "" : variant == 2 ? "opening/map/" :
                "priston-regression-missing-base-texture.bmp";
            missing.materials[0].textures.resize(1);
            missing.materials[0].textures[0].texture = 0;
            if (variant == 4)
            {
                missing.materials[0].textureMode = 1;
                missing.materials[0].animationTextures = {0};
            }
        }
        const auto model = std::make_shared<const smLib3d::Model>(std::move(missing));
        for (bool gpu : {false, true})
        {
            const auto image = fixture.Draw(model, -1, false, gpu, {}, false);
            Require(Center(image) == 0 && Center(image, 1) == 0 && Center(image, 2) == 0,
                "Missing Priston base texture painted a visible surface");
            Require(Center(fixture.Draw(model, -1, true, gpu, {}, false)) == 255,
                "Suppressed Priston surface still cast a shadow");
        }
    }
}
void NativeEquipmentOverlay(Fixture &fixture)
{
    auto overlayAsset = Triangle();
    AddTexture(overlayAsset, smLib3d::TextureSemantic::BaseColor,
        {200, 0, 0, 255, 0, 200, 0, 255}, 2);
    const auto &overlayImage = overlayAsset.textures[0];
    for(bool secondary : {false, true})
    {
        auto asset = Triangle();
        asset.materials[0].model = smLib3d::MaterialModel::Priston;
        AddTexture(asset, smLib3d::TextureSemantic::BaseColor, {0, 0, 0, 255});
        for(auto &uv : asset.meshes[0].uvSets[0]) uv = {0.25, 0.5};
        if(secondary) asset.meshes[0].uvSets.push_back(std::vector<smLib3d::Vec2f>(3, {0.75, 0.5}));
        auto model = std::make_shared<const smLib3d::Model>(std::move(asset));
        ActorFrameMesh source;
        source.InitializeAsset(model, {});
        smLib3d::Pose pose(model);
        ModernActorResources resource;
        const POINT3D light{0, 256, 0};
        Require(Prepared(fixture, [&] { return resource.UpdateAsset(fixture.backend.Device(), fixture.backend.Context(),
            source, pose, light, 1, 0, &fixture.textures); }), "Native equipment upload failed");
        const auto load = [&] {
            return fixture.textures.LoadAsset(fixture.backend.Device(), fixture.backend.Context(), overlayImage, {},
                AssetTextureUsage::PristonColor, &fixture);
        };
        auto texture = load();
        if (texture == ModernTextureHandle{})
        {
            fixture.textures.FinishPreparedTextures(fixture.backend.Device());
            texture = load();
        }
        Require(texture != ModernTextureHandle{}, "Equipment overlay upload failed");
        WorldFrameResources frames;
        const float anchor[3]{}, offset[2]{};
        frames.Capture(resource, fixture.textures, fixture.constants, {}, anchor, 0, true,
            false, false, texture, offset);
        const auto &frame = frames.Get(0);
        Require(frame.batches[0].equipmentOverlay && frame.batches[0].baseTextureCount == 2 &&
            resource.SkinnedBatches()[0].descriptor.textureCount == 1,
            "Equipment overlay was lost or mutated the native material");
        fixture.textures.ReleaseOwner(&fixture);
        resource.Shutdown();
        Require(fixture.backend.BeginFrame(), "Equipment overlay frame failed");
        fixture.backend.Clear(0, 0, 0, 1);
        fixture.renderer.ResetStatistics();
        fixture.renderer.DrawSkinned(fixture.backend.Context(), *frame.skinnedGeometry, frame.batches,
            frame.palette.data(), static_cast<int>(frame.palette.size() / kSkinningPaletteFloats),
            frame.constants, {}, anchor, true, &frame.textures);
        const auto image = fixture.Read();
        if(Center(image, secondary ? 1 : 0) < 198 || Center(image, secondary ? 0 : 1) > 2)
            std::fprintf(stderr, "Equipment secondary=%d RGB=%u,%u,%u source UV=%g,%g draws=%llu rejected=%llu pins=%zu palettes=%zu textures=%d,%d\n", secondary,
                Center(image, 0), Center(image, 1), Center(image, 2), source.Vertices()[0].uv[0][0], source.Vertices()[0].uv[1][0],
                static_cast<unsigned long long>(fixture.renderer.Statistics().submittedDraws),
                static_cast<unsigned long long>(fixture.renderer.Statistics().rejectedBatches), frame.texturePins.size(), frame.palette.size(),
                frame.textures[0].stages[0] != ModernTextureHandle{}, frame.textures[0].stages[1] != ModernTextureHandle{});
        Require(Center(image, secondary ? 1 : 0) >= 198 && Center(image, secondary ? 0 : 1) <= 2,
            "Equipment overlay lost authored UV1, UV0 fallback or captured texture lifetime");
    }
}
void Hq(Fixture &fixture, const std::filesystem::path &directory, const std::filesystem::path &output)
{
    std::filesystem::create_directories(output);
    std::vector<std::filesystem::path> files = {directory / "glb/base_basic_pbr.glb",
        directory / "animated/Meshy_AI_Frostfang_Orc_Shaman_Stand_Talking_Angry.glb"};
    const auto knight = directory / "Solus_the_knight/Solus_the_knight.glb";
    if (std::filesystem::exists(knight)) files.push_back(knight);
    const auto creature = directory / "Mythcreature_round_4/Mythcreature_round_4.glb";
    if (std::filesystem::exists(creature)) files.push_back(creature);
    for (const auto &file : files)
    {
        std::ifstream input(file, std::ios::binary);
        Require(bool(input), "HQ fixture missing");
        std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
        auto model = std::make_shared<const smLib3d::Model>(smLib3d::ImportGlb(bytes));
        ActorFrameMesh mesh;
        mesh.InitializeAsset(model, file.parent_path());
        float low[3] = {1e30f, 1e30f, 1e30f}, high[3] = {-1e30f, -1e30f, -1e30f};
        const auto includeBounds = [&]()
        {
            for (const auto &vertex : mesh.Vertices())
            {
                const float point[] = {vertex.x, vertex.y, vertex.z};
                for (unsigned i = 0; i < 3; ++i)
                {
                    low[i] = std::min(low[i], point[i]);
                    high[i] = std::max(high[i], point[i]);
                }
            }
        };
        includeBounds();
        if (!model->Data().animations.empty())
        {
            smLib3d::Pose pose(model);
            for (double fraction : {0.0, 0.5})
            {
                pose.Evaluate(0, model->Data().animations[0].duration * fraction, false);
                mesh.UpdateAssetPose(pose);
                includeBounds();
            }
        }
        const float radius = std::max({high[0] - low[0], high[1] - low[1], high[2] - low[2]}) * 0.65f;
        Require(radius > 0, "Empty HQ bounds");
        fixture.constants = {};
        auto *matrix = fixture.constants.worldViewProjection;
        matrix[0] = matrix[5] = 1 / radius; matrix[10] = 1 / (radius * 4); matrix[15] = 1;
        for (unsigned i = 0; i < 3; ++i)
        {
            matrix[12 + i] = -(high[i] + low[i]) * 0.5f * matrix[i * 5];
            fixture.constants.cameraPosition[i] = (high[i] + low[i]) * 0.5f;
            fixture.constants.environmentAmbient[i] = 0.35f;
            fixture.constants.environmentSunlight[i] = 1.5f;
        }
        matrix[14] += 0.5f;
        fixture.constants.cameraPosition[2] -= radius * 2;
        fixture.constants.environmentAmbient[3] = 1;
        fixture.constants.environmentToSun[0] = -0.3f;
        fixture.constants.environmentToSun[1] = 0.5f;
        fixture.constants.environmentToSun[2] = -1;
        for (unsigned frame = 0; frame < (model->Data().animations.empty() ? 1u : 2u); ++frame)
        {
            const auto time = model->Data().animations.empty() ? -1 :
                model->Data().animations[0].duration * (frame ? 0.5 : 0);
            const auto image = fixture.Draw(model, time);
            CompareDeformationImages(fixture.Draw(model, time, false, false), image);
            unsigned colored = 0;
            for (std::size_t i = 0; i < image.rgba.size(); i += 4)
                colored += image.rgba[i] + image.rgba[i + 1] + image.rgba[i + 2] > 15;
            Require(colored > 100, "HQ native draw produced an empty image");
            auto path = output / (file.stem().string() + "-" + std::to_string(frame) + ".png");
            const auto png = smLib3d::EncodePng(image);
            std::ofstream imageFile(path, std::ios::binary);
            imageFile.write(reinterpret_cast<const char *>(png.data()), png.size());
            Require(bool(imageFile), "Cannot save HQ render capture");
        }
    }
}
}
int main(int argc, char **argv)
{
    initSinCos();
    const auto window = CreateRenderTestWindow(L"Native asset rendering", Fixture::size, Fixture::size);
    if (!window) return 77;
    int result = 0;
    const auto cache = std::filesystem::temp_directory_path() /
        ("priston-render-cache-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    SetCompressedTextureCacheDirectory(cache);
    try
    {
        Fixture fixture;
        Require(fixture.backend.Initialize(window, Fixture::size, Fixture::size, false), "Backend initialization failed");
        Require(fixture.renderer.Initialize(fixture.backend.Device()), "Shader initialization failed");
        InstanceSnapshots(fixture);
        GroupedShadowSnapshots(fixture);
        ShadowPassReplay(fixture);
        ProceduralSnapshots(fixture);
        NativeEquipmentOverlay(fixture);
        PaletteReplay(fixture);
        Materials(fixture);
        MissingPristonTextures(fixture);
        WeightedDeformation(fixture);
        if (argc == 3) Hq(fixture, argv[1], argv[2]);
    }
    catch (const std::exception &error) { std::fprintf(stderr, "%s\n", error.what()); result = 1; }
    DestroyRenderTestWindow(window);
    std::error_code error;
    std::filesystem::remove_all(cache, error);
    return result;
}
