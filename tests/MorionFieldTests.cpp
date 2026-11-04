#include "core/AngleTables.h"
#include <smLib3d/Library.h>
#include "platform/FileSystem.h"
#include "game/world/fields/FieldDefinitionContext.h"
#include "core/CpuFeatures.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>

namespace
{
void Require(bool value, const std::string& message)
{
    if (!value) throw std::runtime_error(message);
}
}

int RunMorionFieldTests()
{
    Priston::InitializeCpuFeatures();
    initSinCos();
    const auto registered = [] {
        Require(InitField() && FieldCount == 54, "Field registration is incomplete");
        // The original client numbering: Fall_Game at 39 and the later fields after it.
        const char* const stages[] = { "fall_game", "dun-7", "dun-8", "Dun-6a", "dun-9", "mine-1", "sod-2",
            "Slab", "swamp", "ancientW", "SeaA", "Stemple", "HeartOfFire", "CrystalNest", "LandofNurwn" };
        for (int field = 39; field < 54; ++field)
            Require(std::strstr(sField[field].szName, stages[field - 39]) != nullptr,
                "A field is not at its original number: " + std::to_string(field));
        Require(sField[39].State == FIELD_STATE_ACTION && sField[47].State == FIELD_STATE_ACTION,
            "Fall_Game or the swamp lost its side-scrolling camera");
        const auto exitsTo = [](int from, int to)
        {
            for (int warp = 0; warp < sField[from].WarpGateCount; ++warp)
                for (int out = 0; out < sField[from].WarpGate[warp].OutGateCount; ++out)
                    if (sField[from].WarpGate[warp].OutGate[out].lpsField == &sField[to]) return true;
            return false;
        };
        Require(exitsTo(11, 46) && exitsTo(36, 51) && exitsTo(37, 49) && exitsTo(44, 52) && exitsTo(48, 53) &&
            exitsTo(49, 50) && exitsTo(23, 42) && exitsTo(41, 43) && exitsTo(43, 41),
            "A gate into or between the later fields leads elsewhere");
        for (int field = 0; field < FieldCount; ++field)
        {
            for (int gate = 0; gate < sField[field].GateCount; ++gate)
                Require(sField[field].FieldGate[gate].lpsField->szName[0], "A field gate leads to no field");
            for (int warp = 0; warp < sField[field].WarpGateCount; ++warp)
                for (int out = 0; out < sField[field].WarpGate[warp].OutGateCount; ++out)
                    Require(sField[field].WarpGate[warp].OutGate[out].lpsField->szName[0],
                        "A warp gate leads to no field: " + std::to_string(field));
        }
        Require(FieldLimitLevel_Table[42] == 80 && FieldLimitLevel_Table[51] == 125 &&
            FieldLimitLevel_Table[52] == 130 && FieldLimitLevel_Table[53] == 132,
            "The later fields lost their entry levels");
        for (int field = 0; field < FieldCount; ++field)
        {
            Require(sField[field].LimitLevel == FieldLimitLevel_Table[field],
                "A field opens at another level than the table's: " + std::to_string(field));
            for (int warp = 0; warp < sField[field].WarpGateCount; ++warp)
            {
                const auto& gate = sField[field].WarpGate[warp];
                int highest = 0;
                for (int out = 0; out < gate.OutGateCount; ++out)
                    highest = std::max(highest, FieldLimitLevel_Table[gate.OutGate[out].lpsField->FieldCode]);
                Require(gate.LimitLevel == highest,
                    "A warp gate opens at another level than its exits' fields: " + std::to_string(field));
            }
        }
        Require(sField[11].WarpGate[0].LimitLevel == FieldLimitLevel_Table[46] && FieldLimitLevel_Table[46] > 0,
            "Desert 3's gate lets any level into the Secret Laboratory");
        Require(FieldEntryRefused(15, FieldLimitLevel_Table[15] - 1) && !FieldEntryRefused(15, FieldLimitLevel_Table[15]) &&
            !FieldEntryRefused(3, 1) && !FieldEntryRefused(16, 1) && !FieldEntryRefused(-1, 1),
            "The field entry rule changed");
        Require(START_FIELD_MORYON == 21 && sField[21].State == FIELD_STATE_VILLAGE &&
            FieldLimitLevel_Table[21] == 0 && sField[21].ServerCode == PLAY_SERVER_CODE_MAIN,
            "Pillai is no longer the Morion home town");
        for (int field = 19; field <= 21; ++field)
        {
            const auto& area = sField[field];
            const char* stage = area.szName + 19;
            const auto stem = std::strcspn(stage, ".");
            Require(std::strncmp(area.szName, "field\\forever-fall\\", 19) == 0 &&
                std::strncmp(area.szNameMap, "field\\map\\", 10) == 0 &&
                std::strncmp(area.szNameMap + 10, stage, stem) == 0 && area.szNameMap[10 + stem] == '.',
                "Morion area left the forever-fall content");
            Require(area.LimitLevel == 0 && FieldLimitLevel_Table[field] == 0 && area.StgObjCount > 0,
                "Morion area lost its level rule or stage objects");
            for (int object = 0; object < area.StgObjCount; ++object)
                Require(std::strncmp(area.lpStageObjectName[object], "forever-fall\\", 13) == 0,
                    "Stage object uses another area's content");
        }
        bool wingGate = false;
        for (int warp = 0; warp < sField[21].WarpGateCount; ++warp)
            wingGate = wingGate || sField[21].WarpGate[warp].SpecialEffect == 2;
        Require(wingGate, "Pillai lost its wing gate service");
        for (int field = 54; field < FIELD_MAX; ++field)
            Require(!sField[field].szName[0], "A field was registered past the standard table");
    };
    for (int repeat = 0; repeat < 2; ++repeat)
        registered();

    std::set<std::string> missingTextures;
    for (int field : {19, 20, 21})
    {
        auto path = std::filesystem::path(Priston::Platform::NormalizeAssetPath(sField[field].szName));
        path.replace_extension(".smd");
        path = Priston::Platform::NormalizeAssetPath(path);
        smLib3d::LoadOptions options;
        options.role = smLib3d::ImportRole::Stage;
        options.migration = smLib3d::MigrationPolicy::ReadOnly;
        options.migrateTextures = false;
        options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
        const auto asset = smLib3d::Load(path, options).asset;
        std::set<smLib3d::Index> materials;
        std::size_t faces = 0;
        for (const auto &mesh : asset.meshes)
            for (const auto &run : mesh.primitives)
            {
                faces += run.indexCount / 3;
                if (run.material != smLib3d::NoIndex) materials.insert(run.material);
            }
        Require(faces > 0, "Configured Pillai stage cannot load");
        for (const auto index : materials)
            for (const auto &binding : asset.materials[index].textures)
            {
                const auto &texture = asset.textures[binding.texture];
                const auto image = smLib3d::ResolveTexturePath(texture.path, path.parent_path(), std::filesystem::current_path());
                // These FILE32 maps also reference directory-only placeholders.
                // The original GetFileAttributes check accepted those existing
                // directories; they remain unresolved images for render fallback.
                if (image.empty() && !std::filesystem::is_directory(Priston::Platform::NormalizeAssetPath(texture.path.c_str())))
                    missingTextures.insert(texture.path);
            }
    }
    for (const auto& name : missingTextures) std::cout << "Missing referenced texture: " << name << '\n';
    Require(missingTextures.empty(), "A rendered stage material references an unavailable texture");
    // Registration must not depend on the working directory or an asset marker.
    const auto previousDirectory = std::filesystem::current_path();
    struct RestoreDirectory
    {
        std::filesystem::path path;
        ~RestoreDirectory() { std::error_code error; std::filesystem::current_path(path, error); }
    } restore{previousDirectory};
    std::filesystem::current_path(std::filesystem::temp_directory_path());
    registered();
    std::filesystem::current_path(previousDirectory);
    registered();
    std::cout << "Morion areas from forever-fall with their original spawns and real stage loading passed.\n";
    return 0;
}
