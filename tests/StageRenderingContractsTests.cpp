#include "core/AngleTables.h"
#include "core/CpuFeatures.h"
#include "game/world/Stage.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/RenderMath.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { return 0; }
#endif

namespace
{
void Require(bool ok, const char* message)
{
    if(!ok) throw std::runtime_error(message);
}

void MaterialVisibilityAndCells()
{
    smLib3d::Asset asset;
    asset.kind = smLib3d::AssetKind::Stage;
    asset.materials.resize(2);
    for (auto &material : asset.materials)
    {
        material.model = smLib3d::MaterialModel::Priston;
        material.blend = smLib3d::BlendMode::Alpha;
    }
    asset.meshes.resize(1);
    auto &source = asset.meshes[0];
    for (int offset : {0, 2048})
    {
        source.positions.push_back({double(offset), 0, 0});
        source.positions.push_back({double(offset + 32), 0, 0});
        source.positions.push_back({double(offset), 0, 32});
    }
    source.indices = {0,1,2,3,4,5};
    source.primitives = {{0,6,0}};
    auto model = std::make_shared<const smLib3d::Model>(asset);
    Priston::Render::StageMesh mesh;
    Require(mesh.BuildFromAsset(model, {}) && mesh.Batches().size() == 2,
        "solid alpha-coded terrain still groups distant torch receivers together");
    Require(mesh.Batches()[0].boundsMax[0] == 32 && mesh.Batches()[1].boundsMin[0] == 2048,
        "Spatial terrain batches retained map-wide bounds for light selection");
    asset.materials[0].baseColor.w = 1 - double(0.2f);
    model = std::make_shared<const smLib3d::Model>(asset);
    Require(mesh.BuildFromAsset(model, {}) && mesh.Batches()[0].descriptor.writesDepth,
        "Authored float transparency at 0.2 changed the depth-write boundary");
    asset.materials[0].baseColor.w = 1;
    asset.materials[0].surfaceFlags |= smLib3d::SurfaceRenderLatter;
    model = std::make_shared<const smLib3d::Model>(asset);
    Require(mesh.BuildFromAsset(model, {}) && mesh.Batches().size() == 1 &&
        mesh.Batches()[0].descriptor.renderLatter,
        "Late terrain surfaces lost their surface flag or were regrouped into local opaque cells");
    asset.materials[0].surfaceFlags &= ~smLib3d::SurfaceRenderLatter;
    source.primitives = {{0,3,0},{3,3,1}};
    asset.materials[1].renderFlags = sMATS_SCRIPT_NOTVIEW;
    model = std::make_shared<const smLib3d::Model>(asset);
    Require(mesh.BuildFromAsset(model, {}) && mesh.Indices().size() == 3,
        "collision-only wall entered color/shadow geometry");
    Priston::World::Stage collision(model, {});
    Require(collision.GetFloorHeight(2052*fONE,0,4*fONE,64*fONE) == 0,
        "render filtering removed the hidden wall's collision data");
    Require(mesh.BuildFromAsset(model, {}, 0) && mesh.Indices().size() == 6,
        "explicit collision debug visibility did not restore hidden geometry");
    asset.textures.resize(1);
    asset.textures[0].path = "field/morion-peace/";
    source.uvSets.resize(1);
    source.uvSets[0].resize(source.positions.size());
    asset.materials[0].textures.resize(1);
    asset.materials[0].textures[0].texture = 0;
    model = std::make_shared<const smLib3d::Model>(asset);
    Require(mesh.BuildFromAsset(model, {}) &&
        Priston::Render::ResolveAssetBatchTexture(mesh.Batches()[0], 0, 0) == nullptr,
        "Directory-only terrain placeholder became a drawable missing-texture surface");
    asset.textures[0].path += "missing.bmp";
    model = std::make_shared<const smLib3d::Model>(asset);
    Require(mesh.BuildFromAsset(model, {}) &&
        Priston::Render::ResolveAssetBatchTexture(mesh.Batches()[0], 0, 0) != nullptr,
        "An ordinary unresolved image lost the existing missing-texture policy");
}

void AuthoredModelLighting()
{
    smLib3d::Asset asset;
    asset.nodes.resize(1);
    asset.nodes[0].joint = true;
    asset.materials.resize(1);
    asset.materials[0].model = smLib3d::MaterialModel::Priston;
    asset.meshes.resize(1);
    auto &source = asset.meshes[0];
    source.node = 0;
    source.positions = {{0, 0, 0}, {1, 0, 0}, {0, 0, 1}};
    source.normals.assign(3, {0, 1, 0});
    source.colors.assign(3, {0.2, 0.4, 0.6, 1});
    source.indices = {0, 1, 2};
    source.primitives = {{0, 3, 0}};
    source.skin.assign(3, {0, 1});
    source.influences = {{0, 1}};
    source.vertexLighting = smLib3d::VertexLighting::PristonEndpoint;
    source.lightingVectors.assign(3, {0, 70, 0});
    const POINT3D light = {0, 256, 0};
    auto model = std::make_shared<const smLib3d::Model>(smLib3d::Decode(smLib3d::Encode(asset)));
    smLib3d::Pose pose(model);
    Priston::Render::ActorFrameMesh mesh;
    mesh.InitializeAsset(model, {});
    mesh.UpdateAssetPose(pose, &light);
    const auto first = mesh.Vertices()[0];
    Require(first.light[0] == 238 && first.light[1] == 229 && first.light[2] == 217 && first.light[3] == 255,
        "Authored vector magnitude, RGB order or endpoint lighting was lost");
    const auto root = Priston::Render::BuildModelTransform({10000, 20000, 30000}, {}, 2);
    pose.SetRootTransform(root);
    mesh.UpdateAssetPose(pose, &light, 2);
    Require(std::equal(std::begin(first.light), std::end(first.light), mesh.Vertices()[0].light) &&
        mesh.Vertices()[0].ny == 1,
        "Presentation scale/translation changed base lighting or normalized shading normals");
    auto deformation = root;
    deformation(1, 1) *= 2;
    pose.SetNodeWorldTransform(0, deformation);
    mesh.UpdateAssetPose(pose, &light, 2);
    Require(mesh.Vertices()[0].light[0] == 366 && mesh.Vertices()[0].light[1] == 348 &&
        mesh.Vertices()[0].light[2] == 325,
        "Animated scale or authored light overflow was discarded");
    source.vertexLighting = smLib3d::VertexLighting::PristonVector;
    model = std::make_shared<const smLib3d::Model>(asset);
    smLib3d::Pose vectorPose(model);
    vectorPose.SetRootTransform(root);
    vectorPose.SetNodeWorldTransform(0, deformation);
    mesh.InitializeAsset(model, {});
    mesh.UpdateAssetPose(vectorPose, &light, 2);
    Require(mesh.Vertices()[0].light[0] == 257 && mesh.Vertices()[0].light[1] == 257 &&
        mesh.Vertices()[0].light[2] == 257,
        "Ordinary source vectors incorrectly followed the bone deformation");
    for (const auto material : {smLib3d::MaterialModel::MetallicRoughness, smLib3d::MaterialModel::Unlit})
    {
        asset.materials[0].model = material;
        model = std::make_shared<const smLib3d::Model>(asset);
        mesh.InitializeAsset(model, {});
        mesh.UpdateAssetPose(smLib3d::Pose(model), &light);
        Require(mesh.Vertices()[0].light[0] == 51 && mesh.Vertices()[0].light[1] == 102 &&
            mesh.Vertices()[0].light[2] == 153,
            "Priston authored lighting overwrote PBR/unlit vertex colors");
    }
}

int propDraws = 0;
int DrawProp(Priston::World::StageObject* object, const POINT3D* camera, const POINT3D*, std::uint32_t)
{
    Require(object && object->Model() && camera->x == -15000 * fONE,
        "stage prop draw lost its object/camera");
    ++propDraws;
    return TRUE;
}

void PropSubmission()
{
    Priston::World::StageObjects objects;
    smLib3d::Asset asset;
    asset.animations.push_back({"prop", 8000 / 4800.0, {}, {}});
    auto model = std::make_shared<const smLib3d::Model>(std::move(asset));
    Require(objects.Add(model, {}, 1000),
        "prop fixture could not be inserted");
    Priston::World::SetStageObjectRenderCallbacks(&DrawProp, nullptr);
    struct ResetCallback { ~ResetCallback() { Priston::World::SetStageObjectRenderCallbacks(nullptr, nullptr); } } reset;
    objects.Draw(-15000 * fONE, 0, -25000 * fONE, 0, 0, 0);
    objects.Draw(-15000 * fONE, 0, -25000 * fONE, 0, 0, 0);
    Require(propDraws == 2, "stage props still depend on stale software map scanlines");
    Priston::World::StageObject object(model, {}, 1000);
    object.frameTicks = 160;
    object.Advance(1050);
    Require(object.frameTicks == 260, "stage prop animation cadence changed");
    object.frameTicks = 7998;
    object.Advance(1051);
    Require(object.frameTicks == 8000, "stage prop wraps at its inclusive endpoint");
    object.Advance(1052);
    Require(object.frameTicks == 162, "stage prop lost its wrap offset");
    object.Advance(10000);
    Require(object.frameTicks == 160, "stage prop long-gap recovery changed");
    Priston::World::StageObject wrap(model, {}, 0xfffffff0u);
    wrap.frameTicks = 160;
    wrap.Advance(0x10u);
    Require(wrap.frameTicks == 224 && object.frameTicks == 160,
        "clock wrap or shared-model instance clocks changed");
    Priston::World::StageObject fixed(std::make_shared<const smLib3d::Model>(smLib3d::Asset{}), {}, 1000);
    fixed.frameTicks = 160;
    fixed.Advance(1100);
    Require(fixed.frameTicks == 0, "static stage prop invalidates deformation every frame");
}

void AuthoredPropPlacement()
{
    smLib3d::Asset asset;
    asset.origin = {10000, 50, -5000};
    for (double x : {25.0, -70.0})
    {
        smLib3d::Node node;
        node.name = std::to_string(x);
        node.local(0, 3) = x;
        smLib3d::Mesh mesh;
        mesh.node = asset.nodes.size();
        mesh.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
        mesh.indices = {0, 1, 2};
        mesh.primitives = {{0, 3, smLib3d::NoIndex}};
        asset.nodes.push_back(node);
        asset.meshes.push_back(mesh);
    }
    Priston::World::StageObject object(std::make_shared<const smLib3d::Model>(std::move(asset)), {}, 0);
    std::vector<smLib3d::Vec3> positions;
    object.Evaluate().Skin(1, positions);
    Require(positions[0].x == 9930 && positions[0].y == 50 && positions[0].z == -5000,
        "stage prop applied its first node's translation to the other meshes");
    object.Evaluate(2).Skin(1, positions);
    Require(positions[0].x == 9835 && positions[0].y == 50 && positions[0].z == -5000,
        "stage prop scale lost its first-node anchor or double-scaled asset origin");
    auto authored = object.Model()->Data();
    authored.hasAuthoredPivot = true;
    authored.authoredPivot = {-10, 0, 0};
    Priston::World::StageObject explicitPivot(std::make_shared<const smLib3d::Model>(
        smLib3d::Decode(smLib3d::Encode(authored))), {}, 0);
    explicitPivot.Evaluate(2).Skin(1, positions);
    Require(positions[0].x == 9870 && explicitPivot.Anchor().x == 9990 * fONE,
        "serialized prop reference point was replaced by the first drawable node");

    smLib3d::NodeTrack track;
    track.node = 1;
    track.end = 1;
    track.translations = {{0, {-70, 0, 0}, {}, {}}, {1, {-50, 0, 0}, {}, {}}};
    authored.animations.push_back({"prop", 1,
        {std::make_shared<const smLib3d::NodeTrack>(std::move(track))}, {}});
    Priston::World::StageObject animated(std::make_shared<const smLib3d::Model>(authored), {}, 0);
    animated.frameTicks = 2400;
    animated.Evaluate(2).Skin(1, positions);
    Require(positions[0].x == 9890 && animated.frameTicks == 2400,
        "prop evaluation changed the game frame or its scaled animation placement");
    animated.frameTicks = -1;
    animated.Evaluate(1).Skin(1, positions);
    Require(positions[0].x == 9940 && animated.frameTicks == -1,
        "negative prop frame resampled animation instead of retaining the current pose");
    animated.frameTicks = 4800;
    animated.Evaluate(2).Skin(1, positions);
    Require(positions[0].x == 9910,
        "explicit prop endpoint looped instead of sampling the final animation pose");
}

void Assets(const std::filesystem::path& root)
{
    std::filesystem::current_path(root);
    for(const char* path : {"field/dungeon/dun-1.smd", "field/dungeon/dun-5.smd",
        "field/castle/castle.smd", "field/Boss/Boss.smd"})
    {
        smLib3d::LoadOptions options;
        options.role = smLib3d::ImportRole::Stage;
        options.migration = smLib3d::MigrationPolicy::ReadOnly;
        options.migrateTextures = false;
        options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
        auto model = std::make_shared<const smLib3d::Model>(smLib3d::Load(path, options).asset);
        unsigned visibleFaces = 0, totalFaces = 0;
        for (const auto &source : model->Data().meshes)
            for (const auto &run : source.primitives)
            {
                totalFaces += static_cast<unsigned>(run.indexCount / 3);
                const auto *material = run.material == smLib3d::NoIndex ? nullptr : &model->Data().materials[run.material];
                if (!material || (material->enabled && !(material->renderFlags & sMATS_SCRIPT_NOTVIEW)))
                    visibleFaces += static_cast<unsigned>(run.indexCount / 3);
            }
        Priston::Render::StageMesh mesh;
        Require(mesh.BuildFromAsset(model, std::filesystem::path(path).parent_path()) && mesh.Indices().size() == visibleFaces * 3,
            "field render mesh does not match its authored visible faces");
        std::cout << path << ": " << visibleFaces << " visible faces, "
            << totalFaces - visibleFaces << " collision-only faces, " << model->Data().lights.size() << " lights\n";
    }
    const char wheel[] = "field/dungeon/dun-1-wheel.ase";
    smLib3d::LoadOptions options;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    options.migrateTextures = false;
    options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
    auto loaded = smLib3d::Load(wheel, options);
    auto model = std::make_shared<const smLib3d::Model>(std::move(loaded.asset));
    Priston::World::StageObject object(model, "field/dungeon", 0);
    Priston::Render::ActorFrameMesh mesh;
    mesh.InitializeAsset(model, object.Directory());
    object.frameTicks = 160;
    mesh.UpdateAssetPose(object.Evaluate());
    Require(!mesh.Empty(), "dungeon wheel produces no geometry");
    const auto first = mesh.Vertices();
    object.frameTicks = 1600;
    mesh.UpdateAssetPose(object.Evaluate());
    Require(first.size() == mesh.Vertices().size(),
        "dungeon wheel animation changed topology");
    bool moved = false;
    for(std::size_t i = 0; i < first.size(); ++i)
        moved |= first[i].x != mesh.Vertices()[i].x || first[i].y != mesh.Vertices()[i].y ||
            first[i].z != mesh.Vertices()[i].z;
    Require(moved, "dungeon wheel animation is frozen");
    std::cout << wheel << ": loaded, " << first.size() << " animated vertices\n";
}
}

int main(int argc, char** argv)
{
    try
    {
        Priston::InitializeCpuFeatures();
        initSinCos();
        MaterialVisibilityAndCells();
        AuthoredModelLighting();
        PropSubmission();
        AuthoredPropPlacement();
        if(argc == 2) Assets(argv[1]);
    }
    catch(const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    return 0;
}
