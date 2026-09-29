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

namespace
{
void Require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}
}

int RunMorionFieldTests()
{
    Priston::InitializeCpuFeatures();
    initSinCos();
    const auto registered = [] {
        Require(InitField() && FieldCount == 45, "Field registration is incomplete");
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
        for (int field = 45; field < FIELD_MAX; ++field)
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
