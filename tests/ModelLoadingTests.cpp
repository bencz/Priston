#include "assets/models/PatternCache.h"
#include "assets/models/ModelMetadata.h"
#include "assets/models/FieldModels.h"
#include "core/GameUnits.h"
#include "game/world/Stage.h"
#ifndef _W_SERVER
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "game/world/field.h"
#include "app/playmain.h"
#endif
#include <chrono>
#include <random>
#include <vector>
#include <thread>
#include <iterator>
#include <cstring>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

int LoadOftenMeshPattern(char *name);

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
    // A client keeps retired models while they fit its budget, the most recently retired first.
    const auto oneModel = Priston::Assets::RetainedCharacterBytes();
    if (retiredReference.expired() || oneModel == 0)
        throw std::runtime_error("Client retirement released a model within its budget");
    Priston::Assets::SetRetainedCharacterBudget(oneModel);
    const auto otherFile = root / "other.smd";
    smLib3d::Save(otherFile, asset);
    Priston::Assets::RetireCharacterModel(Priston::Assets::LoadCharacterModel(otherFile.string().c_str()));
    std::filesystem::remove(otherFile);
    if (!retiredReference.expired() || Priston::Assets::RetainedCharacterBytes() > oneModel)
        throw std::runtime_error("Client retirement kept the older model past its budget");
    Priston::Assets::SetRetainedCharacterBudget(std::size_t{256} << 20);
#endif
    Priston::Assets::ClearModelCache();
    if (!retiredReference.expired())
        throw std::runtime_error("Model cache shutdown retained retired game data");

    // A field's model list records each model once; loading the field preloads them on background jobs, and the
    // game's load takes the preloaded instance without rereading the file. A preload and a load of one name share
    // one build.
    Priston::Assets::SetFieldModelDirectory(root / "field-models");
    const auto fieldFile = root / "field-monster.smd";
    smLib3d::Save(fieldFile, asset);
    const auto fieldModel = fieldFile.string();
    Priston::Assets::NoteFieldModel("field\\test\\stage.ase", fieldModel.c_str());
    Priston::Assets::NoteFieldModel("field\\test\\stage.ase", fieldModel.c_str());
    {
        std::ifstream list(root / "field-models" / "field_test_stage.ase.txt");
        std::string line;
        int lines = 0;
        while (std::getline(list, line)) lines += line == fieldModel;
        if (lines != 1)
            throw std::runtime_error("A field's model list did not record its model exactly once");
    }
    Priston::Assets::PreloadFieldModels("field\\test\\stage.ase");
    const auto preloaded = Priston::Assets::LoadCharacterModel(fieldModel.c_str());
    std::filesystem::remove(fieldFile);
    if (!preloaded || Priston::Assets::LoadCharacterModel(fieldModel.c_str()) != preloaded)
        throw std::runtime_error("A field's preloaded model was not the one the game loaded");
    Priston::Assets::ClearFieldModels();
    const auto sharedFile = root / "shared-build.smd";
    smLib3d::Save(sharedFile, asset);
    const auto sharedModel = sharedFile.string();
    auto background = Priston::Assets::PreloadCharacterModel(sharedModel.c_str());
    const auto foreground = Priston::Assets::LoadCharacterModel(sharedModel.c_str());
    if (!foreground || background.get() != foreground)
        throw std::runtime_error("A preload and a load of one model built it twice");
    std::filesystem::remove(sharedFile);
    Priston::Assets::ClearModelCache();

    // Model metadata decodes on worker threads: the INI reader's scratch is each thread's own, so concurrent decodes
    // of one text INI all read what a serial decode reads.
    {
        std::ifstream source(std::filesystem::path(PRISTON_TEST_CLIENT_ROOT) / "char" / "tmABCD" / "A001.ini", std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(source)), std::istreambuf_iterator<char>());
        if (text.empty())
            throw std::runtime_error("The text INI fixture is missing");
        const auto link = text.find("*\xc6\xc4\xc0\xcf\xbf\xac\xb0\xe1");
        if (link != std::string::npos)
            text.erase(link, text.find('\n', link) - link);
        // The metadata decoder keeps the INX contract's 64-byte paths: short names in the working directory, one a
        // thread, each decode parsing the text (its compiled INX removed).
        const auto decode = [](const std::string &name, smMODELINFO *info) {
            auto path = name;
            const bool decoded = smModelDecode(path.data(), info);
            std::error_code error;
            std::filesystem::remove(std::filesystem::path(name).replace_extension(".inx"), error);
            return decoded;
        };
        // The client and server runs of this test share the directory: each takes its own names.
        const auto run = std::to_string(std::random_device{}());
        std::vector<std::string> names;
        for (int thread = 0; thread < 8; ++thread)
        {
            names.push_back("decode-" + run + "-" + std::to_string(thread) + ".ini");
            std::ofstream output(names.back(), std::ios::binary);
            output << text;
        }
        std::vector<smMODELINFO> references(names.size());
        for (std::size_t thread = 0; thread < names.size(); ++thread)
            if (!decode(names[thread], &references[thread]) || !references[thread].szModelFile[0])
                throw std::runtime_error("The text INI fixture did not decode");
        std::atomic<int> mismatches{0};
        std::vector<std::thread> threads;
        for (int thread = 0; thread < 8; ++thread)
            threads.emplace_back([&, thread] {
                for (int pass = 0; pass < 30; ++pass)
                {
                    smMODELINFO info{};
                    if (!decode(names[thread], &info) || std::memcmp(&info, &references[thread], sizeof(info)) != 0)
                        ++mismatches;
                }
            });
        for (auto &thread : threads)
            thread.join();
        for (const auto &name : names)
            std::filesystem::remove(name);
        if (mismatches)
            throw std::runtime_error("Concurrent metadata decodes read each other's lines");
    }

    // The world's often-used models are preloads, one per name, that the game's load takes; releasing them waits.
    {
        const auto oftenFile = root / "often.smd";
        smLib3d::Save(oftenFile, asset);
        auto often = oftenFile.string();
        LoadOftenMeshPattern(often.data());
        LoadOftenMeshPattern(often.data());
        const auto loaded = Priston::Assets::LoadCharacterModel(often.c_str());
        std::weak_ptr<const Priston::Assets::CharacterModel> released = loaded;
        std::filesystem::remove(oftenFile);
        if (!loaded || Priston::Assets::LoadCharacterModel(often.c_str()) != loaded)
            throw std::runtime_error("An often-used model was not the preloaded one");
        Priston::Assets::ClearPreloadedModels();
        Priston::Assets::ClearModelCache();
        if (loaded.use_count() != 1)
            throw std::runtime_error("Releasing the often-used models kept a preload");
    }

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
#ifndef _W_SERVER
    {
        // A neighbouring field's stage builds on a job: the request publishes nothing, the game thread publishes the
        // built stage, and loading a requested field takes the job's stage instead of loading it again.
        const auto previous = std::filesystem::current_path();
        std::filesystem::current_path(PRISTON_TEST_CLIENT_ROOT);
        sFIELD nearField{}, otherField{};
        std::strcpy(nearField.szName, "Field\\Boss\\Boss.ase");
        std::strcpy(otherField.szName, "Field\\Boss\\Boss.ase");
        RequestStageFromField(&nearField, nullptr);
        if (StageField[0] || smGameStage[0])
            throw std::runtime_error("A stage request published its stage before it was built");
        Priston::World::Stage *first = MainPendingStage(true);
        if (!first || !first->Ready() || smGameStage[0] != first || StageField[0] != &nearField)
            throw std::runtime_error("The game thread did not publish the stage built on a job");
        {
            // Floor heights over the stage, from a dense grid and pseudo-random points, against the sums the per-face
            // code gave before the heights were vectorized.
            const auto rect = first->MapRectangle();
            std::uint64_t state = 0x9e3779b97f4a7c15ull, solid = 0, any = 0;
            const auto next = [&state](int low, int high) {
                state ^= state << 13; state ^= state >> 7; state ^= state << 17;
                return low + static_cast<int>(state % static_cast<std::uint64_t>(high - low + 1));
            };
            for (int z = rect.top; z <= rect.bottom; z += 97 * 4)
                for (int x = rect.left; x <= rect.right; x += 89 * 4)
                {
                    solid = solid * 31 + static_cast<std::uint32_t>(first->GetHeight(x, z));
                    any = any * 31 + static_cast<std::uint32_t>(first->GetHeight2(x, z));
                }
            for (int index = 0; index < 50000; ++index)
            {
                const int x = next(rect.left, rect.right), z = next(rect.top, rect.bottom);
                solid = solid * 31 + static_cast<std::uint32_t>(first->GetHeight(x, z));
                any = any * 31 + static_cast<std::uint32_t>(first->GetHeight2(x, z));
            }
            if (solid != 8951118314940840642ull || any != 9337333288700201310ull)
                throw std::runtime_error("Stage floor heights changed");
        }
        RequestStageFromField(&otherField, &nearField);
        Priston::World::Stage *second = LoadStageFromField(&otherField, &nearField);
        if (!second || smGameStage[1] != second || StageField[1] != &otherField || MainPendingStage(false))
            throw std::runtime_error("Loading a requested field did not take the stage built on its job");
        RequestStageFromField(&nearField, nullptr);
        if (MainPendingStage(true))
            throw std::runtime_error("A request for a published field built its stage again");
        delete smGameStage[0];
        delete smGameStage[1];
        smGameStage[0] = smGameStage[1] = nullptr;
        StageField[0] = StageField[1] = nullptr;
        std::filesystem::current_path(previous);
    }
#endif
    std::cout << "Model loading preserves role-specific image policy and shared game data.\n";
    return 0;
}
