#include "assets/models/PatternCache.h"
#include "core/GameUnits.h"
#include "game/world/Stage.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

int RunModelLoadingTests()
{
    const auto root = std::filesystem::temp_directory_path() /
        ("priston-model-loading-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(root);
    struct Cleanup
    {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
    } cleanup{root};
    smLib3d::Asset asset;
    asset.nodes.resize(1);
    asset.materials.resize(1);
    asset.materials[0].textures.resize(1);
    asset.materials[0].textures[0].texture = 0;
    asset.textures.push_back({"color.png", {}, smLib3d::ColorSpace::Srgb, {}});
    asset.meshes.resize(1);
    auto &mesh = asset.meshes[0];
    mesh.node = 0;
    mesh.positions = {{0, 0, 0}, {2, 0, 0}, {0, 3, 0}};
    mesh.uvSets = {{{0, 0}, {1, 0}, {0, 1}}};
    mesh.indices = {0, 1, 2};
    mesh.primitives = {{0, 3, 0}};
    asset.animations.resize(1);
    asset.animations[0].duration = 2;
    smLib3d::NodeTrack track;
    track.node = 0;
    track.end = 2;
    track.translations = {{0, {}}, {2, {4, 0, 0}}};
    asset.animations[0].tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(track));
    const auto file = root / "model.smd";
    smLib3d::Save(file, asset);
    [[maybe_unused]] const auto written = std::filesystem::last_write_time(file);
    const auto png = smLib3d::EncodePng({1, 1, {12, 34, 56, 255}});
    {
        std::ofstream image(root / "color.png", std::ios::binary);
        image.write(reinterpret_cast<const char *>(png.data()), png.size());
    }
    std::filesystem::path directory;
    auto model = Priston::Assets::LoadModel(file, directory);
    const auto character = Priston::Assets::LoadCharacterModel(file.string().c_str());
    // Runtime metadata still names ASE files. An installed binary must win
    // even when an obsolete authoring source and dependency remain nearby.
    const auto source = root / "model.ase";
    { std::ofstream authoring(source); authoring << "obsolete authoring data"; }
    const auto compiledTime = std::filesystem::last_write_time(file);
    const auto runtime = Priston::Assets::LoadModel(source, directory, root / "missing-motion.ase");
    if (runtime->Data().meshes[0].positions[1].x != 2 ||
        std::filesystem::last_write_time(file) != compiledTime)
        throw std::runtime_error("Runtime load revisited authoring data instead of its installed SMD");
    Priston::Assets::SetModelReimport(true);
    bool reimportFailed = false;
    try { Priston::Assets::LoadModel(source, directory); }
    catch (const smLib3d::Error &) { reimportFailed = true; }
    Priston::Assets::SetModelReimport(false);
    if (!reimportFailed)
        throw std::runtime_error("Explicit reimport silently reused the compiled model");
    if (character->model != model || character->widthFixed != 2 * fONE ||
        character->heightFixed != 3 * fONE || character->durationTicks != 9600 ||
        model->Data().meshes[0].indices != mesh.indices)
        throw std::runtime_error("Model load changed shared geometry, animation or game dimensions");
#ifdef _W_SERVER
    if (model->Data().texturesMigrated || model->Data().textures[0].path != "color.png" ||
        std::filesystem::exists(root / "smTextures") || std::filesystem::last_write_time(file) != written)
        throw std::runtime_error("Server model load migrated images or republished an unchanged SMD2");
#else
    if (!model->Data().texturesMigrated || !std::filesystem::is_regular_file(directory / model->Data().textures[0].path) ||
        model->Data().textures[0].path == "color.png")
        throw std::runtime_error("Client model load stopped publishing its required texture");
#endif
    model = Priston::Assets::LoadModel(file, directory);
    // Different model files retain different geometry but reuse byte-identical
    // immutable animation tracks through the actual client/server cache.
    asset.meshes[0].positions[1].x = 5;
    const auto secondFile = root / "second.smd";
    smLib3d::Save(secondFile, asset);
    auto second = Priston::Assets::LoadModel(secondFile, directory);
    if (second == model || second->Data().meshes[0].positions[1].x != 5 ||
        second->Data().animations[0].tracks[0] != model->Data().animations[0].tracks[0])
        throw std::runtime_error("Different models duplicated their identical animation storage");
    smLib3d::Pose firstPose(model), secondPose(second);
    firstPose.Evaluate(0, 0.5, false);
    secondPose.Evaluate(0, 1.5, false);
    if (firstPose.World()[0](0, 3) != 1 || secondPose.World()[0](0, 3) != 3)
        throw std::runtime_error("Sharing immutable tracks coupled independent pose clocks");

    // A replacement with distinct channel data must remain distinct even when
    // the source node and clip identities match.
    track.translations.back().value.x = 8;
    asset.animations[0].tracks[0] = std::make_shared<const smLib3d::NodeTrack>(track);
    const auto differentFile = root / "different.smd";
    smLib3d::Save(differentFile, asset);
    std::weak_ptr<const smLib3d::NodeTrack> releasedTrack;
    {
        auto different = Priston::Assets::LoadModel(differentFile, directory);
        releasedTrack = different->Data().animations[0].tracks[0];
        if (releasedTrack.lock() == model->Data().animations[0].tracks[0])
            throw std::runtime_error("Model cache merged different animations");
        smLib3d::Pose differentPose(different);
        differentPose.Evaluate(0, 1, false);
        if (differentPose.World()[0](0, 3) != 4)
            throw std::runtime_error("Model cache changed distinct animation values");
    }
    if (!releasedTrack.expired())
        throw std::runtime_error("Animation cache retained a track after its last model/pose was released");

    // Body/head, NPC and monster meshes use the same role-independent SMB cache.
    // Removing only the fixture SMB after the first load detects any reread for
    // a different mesh and exercises ASE metadata versus native SMB path aliases.
    std::weak_ptr<const smLib3d::Model> releasedSkeleton;
    {
        smLib3d::Asset rig;
        rig.nodes.resize(1);
        rig.nodes[0].name = "Bip01";
        rig.nodes[0].joint = true;
        rig.animations = asset.animations;
        rig.sourceMotionRanges = {{0, 1}, {1, 2}};
        rig.texturesMigrated = true;
        const auto rigFile = root / "shared.smb";
        smLib3d::Save(rigFile, rig);
        auto bound = asset;
        bound.nodes[0].name = "body";
        bound.meshes[0].node = 1;
        bound.meshes[0].skin.assign(3, {0, 1});
        bound.meshes[0].influences = {{0, 1}};
        bound.animations.clear();
        smLib3d::BindSkeleton(bound, std::make_shared<const smLib3d::Model>(std::move(rig)), {"Bip01"});
        bound.skeletonPath = "shared.smb";
        const auto bodyFile = root / "bound-body.smd", headFile = root / "bound-head.smd";
        smLib3d::Save(bodyFile, bound);
        bound.meshes[0].positions[1].x = 9;
        smLib3d::Save(headFile, bound);
        auto body = Priston::Assets::LoadModel(bodyFile, directory, root / "shared.ase");
        releasedSkeleton = body->Data().skeleton;
        std::filesystem::remove(rigFile);
        auto head = Priston::Assets::LoadModel(headFile, directory);
        if (head == body || head->Data().skeleton != body->Data().skeleton ||
            head->Data().animations[0].tracks[0] != body->Data().animations[0].tracks[0] ||
            head->Data().sourceMotionRanges[1].x != 1 || head->Data().meshes[0].positions[1].x != 9)
            throw std::runtime_error("Different SMDs failed to reuse their shared SMB or lost mesh/INX data");
        smLib3d::Pose bodyPose(body), headPose(head);
        bodyPose.Evaluate(0, 0.5, false);
        headPose.Evaluate(0, 1.5, false);
        if (bodyPose.World()[0](0, 3) != 2 || headPose.World()[0](0, 3) != 6)
            throw std::runtime_error("Shared SMB coupled independent animation clocks");
    }
    if (!releasedSkeleton.expired())
        throw std::runtime_error("SMB cache retained a rig without a model or pose owner");

    // Retiring a live game model used to keep it available for a later spawn or
    // equipment change. Removing the fixture makes an accidental reread fail.
    const auto retiredFile = root / "retired.smd";
    smLib3d::Save(retiredFile, asset);
    auto retired = Priston::Assets::LoadCharacterModel(retiredFile.string().c_str());
    std::weak_ptr<const Priston::Assets::CharacterModel> retiredReference = retired;
    Priston::Assets::RetireCharacterModel(std::move(retired));
    std::filesystem::remove(retiredFile);
    for (unsigned release = 1; release < 32; ++release)
    {
        retired = Priston::Assets::LoadCharacterModel(retiredFile.string().c_str());
        if (retired != retiredReference.lock())
            throw std::runtime_error("Game retirement lost the reusable model identity");
        Priston::Assets::RetireCharacterModel(std::move(retired));
    }
    if (retiredReference.expired())
        throw std::runtime_error("Game retirement released a pending model too early");
    retired = Priston::Assets::LoadCharacterModel(retiredFile.string().c_str());
    Priston::Assets::RetireCharacterModel(std::move(retired));
#ifdef _W_SERVER
    if (retiredReference.expired())
        throw std::runtime_error("Server retirement lost the last cached model reference");
#else
    if (!retiredReference.expired())
        throw std::runtime_error("Client retirement failed to drain its pending batch");
#endif
    Priston::Assets::ClearModelCache();
    if (!retiredReference.expired())
        throw std::runtime_error("Model cache shutdown retained retired game data");

    smLib3d::Asset terrainAsset;
    terrainAsset.kind = smLib3d::AssetKind::Stage;
    terrainAsset.texturesMigrated = true;
    terrainAsset.meshes.resize(1);
    auto &terrainMesh = terrainAsset.meshes.front();
    terrainMesh.positions = {{-64, 6, -64}, {64, 6, -64}, {0, 6, 64}};
    terrainMesh.normals.assign(3, {0, 1, 0});
    terrainMesh.colors.assign(3, {1, 1, 1, 1});
    terrainMesh.indices = {0, 1, 2};
    terrainMesh.primitives = {{0, 3, smLib3d::NoIndex}};
    const auto terrainFile = root / "terrain.smd";
    smLib3d::Save(terrainFile, terrainAsset);
    auto terrainSource = Priston::Assets::LoadModel(terrainFile, directory, {}, smLib3d::ImportRole::Stage);
    std::weak_ptr<const smLib3d::Model> terrainReference = terrainSource;
    Priston::World::Stage terrain;
    if (!Priston::World::LoadStage(terrain, terrainFile, {}, Priston::World::Stage::Content::CollisionOnly))
        throw std::runtime_error("Server terrain loading failed");
    terrainSource.reset();
    if (!terrainReference.expired() || !terrain.Ready() || terrain.Model() ||
        terrain.GetHeight(0, 0) != 6 * fONE ||
        terrain.GetFloorHeight(0, 6 * fONE, 0, 32 * fONE) != 6 * fONE ||
        terrain.MapRectangle().left != -64 * fONE)
        throw std::runtime_error("Collision-only terrain retained render data or changed game queries");
    bool replacementFailed = false;
    try { terrain.Reset(model, {}); }
    catch (const smLib3d::Error &) { replacementFailed = true; }
    if (!replacementFailed || !terrain.Ready() || terrain.GetHeight(0, 0) != 6 * fONE)
        throw std::runtime_error("Rejected terrain replacement lost the active collision data");
    if (!Priston::World::LoadStage(terrain, terrainFile) || !terrain.Model() ||
        terrain.GetHeight(0, 0) != 6 * fONE)
        throw std::runtime_error("Default client terrain load lost rendering or changed collision");
    std::cout << "Model loading preserves role-specific image policy and shared game data.\n";
    return 0;
}
