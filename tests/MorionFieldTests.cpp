#include "game/world/fields/FieldDefinitionContext.h"
#include "core/CpuFeatures.h"

#include <algorithm>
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
    smSetMaterialTextureLoadMode(smMATERIAL_TEXTURE_LOAD_MODE::SimulationMetadata);
    for (int repeat = 0; repeat < 2; ++repeat)
    {
        Require(InitField() && FieldCount == 48, "Field registration is incomplete");
        Require(START_FIELD_MORYON == 21 && sField[21].State == FIELD_STATE_VILLAGE &&
            FieldLimitLevel_Table[21] == 0, "Ruined map replaced the Morion home town");
        for (int index = 0; index < 3; ++index)
        {
            const auto& original = sField[19 + index];
            const auto& destroyed = sField[45 + index];
            Require(!original.ReservedForFutureUse && destroyed.ReservedForFutureUse,
                "Experimental field simulation was enabled");
            Require(original.GuideMapSource == 19 + index && destroyed.GuideMapSource == 19 + index,
                "Field geographical bounds do not match their source");
            Require(std::strstr(original.szName, "morion-peace") &&
                std::strstr(original.szServerConfig, "morion-peace"), "Original map shares ruined map assets or spawns");
            Require(destroyed.State == FIELD_STATE_RUIN && destroyed.LimitLevel == 130 &&
                FieldLimitLevel_Table[destroyed.FieldCode] == 130,
                "Ruined map combat/level rules disagree between client and server");
            Require(!destroyed.szServerConfig[0] && std::strstr(destroyed.szName, "forever-fall"),
                "Ruined map stopped using release content");
            for (int gate = 0; gate < destroyed.GateCount; ++gate)
                Require(destroyed.FieldGate[gate].lpsField->FieldCode >= 45 &&
                    destroyed.FieldGate[gate].lpsField->FieldCode <= 47,
                    "Walking between ruins crossed into the original area");
            for (int warp = 0; warp < destroyed.WarpGateCount; ++warp)
            {
                const auto& connection = destroyed.WarpGate[warp];
                Require(connection.SpecialEffect != 2, "Ruined town retained a wing gate service");
                for (int exit = 0; exit < connection.OutGateCount; ++exit)
                    Require(connection.OutGate[exit].lpsField->FieldCode >= 45 &&
                        connection.OutGate[exit].lpsField->FieldCode <= 47,
                        "A ruined area portal targets an active map");
            }
            Require(original.StgObjCount == destroyed.StgObjCount && original.StgObjCount > 0,
                "Field variant lost its stage objects");
            for (int object = 0; object < original.StgObjCount; ++object)
            {
                Require(std::strstr(original.lpStageObjectName[object], "morion-peace") &&
                    std::strstr(destroyed.lpStageObjectName[object], "forever-fall"),
                    "Stage objects use another variant's content");
            }
        }
        for (int field = 19; field <= 21; ++field)
        {
            const auto& original = sField[field];
            for (int gate = 0; gate < original.GateCount; ++gate)
                Require(original.FieldGate[gate].lpsField->FieldCode < 45,
                    "An experimental area was connected to the live Morion route");
            for (int warp = 0; warp < original.WarpGateCount; ++warp)
                for (int exit = 0; exit < original.WarpGate[warp].OutGateCount; ++exit)
                    Require(original.WarpGate[warp].OutGate[exit].lpsField->FieldCode < 45,
                        "An experimental portal was enabled in the live Morion route");
        }
    }

    smSetMaterialTextureLoadMode(smMATERIAL_TEXTURE_LOAD_MODE::RenderResources);
    std::set<std::string> missingTextures;
    for (int field : {19, 20, 21, 45, 46, 47})
    {
        std::string name = sField[field].szName;
        std::replace(name.begin(), name.end(), '\\', '/');
        name.replace(0, 5, "Field");
        auto path = std::filesystem::path(name).replace_extension(".smd").string();
        auto stage = std::make_unique<smSTAGE3D>();
        Require(stage->LoadFile(path.data()) != 0 && stage->nFace > 0, "Configured Pillai stage cannot load");
        stage->Head = TRUE;
        std::set<int> materials;
        for (int face = 0; face < stage->nFace; ++face)
            materials.insert(stage->Face[face].Vertex[3]);
        for (int index : materials)
        {
            const auto& material = stage->smMaterial[index];
            for (DWORD texture = 0; texture < material.TextureCounter; ++texture)
            {
                const auto* handle = material.smTexture[texture];
                if (handle && GetFileAttributesA(handle->Name) == INVALID_FILE_ATTRIBUTES)
                    missingTextures.insert(handle->Name);
            }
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
    Require(InitField() && FieldCount == 48 && sField[45].ReservedForFutureUse &&
        std::strstr(sField[21].szName, "morion-peace") && FieldLimitLevel_Table[45] == 130,
        "Registration depends on local asset availability");
    std::filesystem::current_path(previousDirectory);
    Require(InitField() && FieldCount == 48, "Field reinitialization failed");
    std::cout << "Original Morion routes, isolated ruined map and real stage loading passed.\n";
    return 0;
}
