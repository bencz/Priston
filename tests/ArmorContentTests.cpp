#include "common.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "game/items/ItemCatalog.h"
#include "game/items/armors/ArmorAppearance.h"
#include "game/actors/playmodel.h"
#include "game/actors/ActorLoadingState.h"
#include "smLib3d/ModelIndex.h"
#include "core/CpuFeatures.h"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
void Require(bool valid, const std::string& message)
{
    if (!valid) throw std::runtime_error(message);
}
std::string AssetPath(std::string path)
{
    return Priston::Platform::ResolveCaseInsensitivePath(Priston::Platform::NormalizeAssetPath(path.c_str()));
}
void VerifyTextures(smPAT3D& mesh)
{
    if (!mesh.smMaterialGroup) return;
    for (DWORD i = 0; i < mesh.smMaterialGroup->MaterialCount; ++i)
    {
        const auto& material = mesh.smMaterialGroup->smMaterial[i];
        for (DWORD texture = 0; texture < material.TextureCounter; ++texture)
        {
            auto* handle = material.smTexture[texture];
            Require(handle && std::filesystem::exists(AssetPath(handle->Name)),
                handle ? std::string("Missing armor texture: ") + handle->Name : "Missing texture handle");
        }
    }
}

void VerifyEquipmentTransitions()
{
    using namespace Priston::Items;
    InitPatterns();
    auto actor = std::make_unique<smCHAR>();
    actor->smCharInfo = {};
    smCHAR* savedPlayer = lpCurPlayer;
    const auto savedAppearance = PlayerArmor;
    lpCurPlayer = actor.get();
    struct Restore
    {
        smCHAR* player;
        ArmorAppearance appearance;
        ~Restore() { ClosePatterns(); lpCurPlayer = player; PlayerArmor = appearance; }
    } restore{savedPlayer, savedAppearance};
    actor->smCharInfo.JOB_CODE = JOBCODE_KNIGHT;
    actor->OnStageField = -1;
    lstrcpy(actor->smCharInfo.szModelName2, szModel_KnightFaceName[0][0]);
    Require(SetPlayerArmor({}, true) && actor->Pattern && actor->MotionInfo,
        "Knight's initial body/head cannot load");

    // Execute the actual equip path, including the neighbouring old armors,
    // new body tiers and the default-body sentinel; do not just test filenames.
    // DA122's basic-body entry records the existing unresolved mapping, not a
    // claim that the asset is a distinct Dragon Armor appearance.
    const char* codes[] = {"DA120", "DA121", "DA122", "DA123", "DA124", "DA125",
        "DA126", "DA127", "DA128", "DA129", "DA301", "DA302", "DA303", "DA304"};
    const char* filenames[] = {"mA020.ini", "mA021.ini", "mA001.ini", "mA022.ini",
        "mA023.ini", "mA024.ini", "mA025.ini", "mA026.ini", "mA027.ini", "mA028.ini",
        "mA029.ini", "mA030.ini", "mA031.ini", "mA032.ini"};
    for (std::size_t i = 0; i < std::size(codes); ++i)
    {
        const int index = FindItemIndex(codes[i]);
        Require(index >= 0, "Missing equip fixture");
        const int request = smLoaderEnd;
        Require(sinSetCharItem(sItem[index].CODE, INVENTORY_POS_ARMOR, TRUE),
            std::string("Equip rejected: ") + codes[i]);
        const std::string expected = std::string(szArmorDirectory) + filenames[i];
        Require(smLoaderEnd == request + 1 && smLoader[request & DATALOADER_MASK].Result &&
            lstrcmpi(actor->smCharInfo.szModelName, expected.c_str()) == 0 &&
            actor->Pattern && !actor->PatLoading && actor->smCharInfo.szModelName2[0] &&
            actor->wStickItems[smPLAYBUFF_ITEM_BODY] == index,
            std::string("Knight body transition failed: ") + codes[i]);
    }
    Require(sinSetCharItem(0, INVENTORY_POS_ARMOR, FALSE), "Default-body reset failed");
    const int request = smLoaderEnd;
    Require(sinSetCharItem(0, INVENTORY_POS_ARMOR, FALSE) && smLoaderEnd == request + 1 &&
        smLoader[request & DATALOADER_MASK].Result && actor->wStickItems[smPLAYBUFF_ITEM_BODY] == -2,
        "Zero CODE must force a body refresh even when the cached appearance is default");
    for (std::size_t i = 0; i < std::size(codes); ++i)
    {
        const int index = FindItemIndex(codes[i]);
        const std::string expected = std::string(szArmorDirectory) + filenames[i];
        const int request = smLoaderEnd;
        Require(SetChrArmor(actor.get(), index) && smLoaderEnd == request + 1 &&
            smLoader[request & DATALOADER_MASK].Result &&
            lstrcmpi(actor->smCharInfo.szModelName, expected.c_str()) == 0,
            std::string("Remote knight appearance disagrees: ") + codes[i]);
        actor->wStickItems[smPLAYBUFF_ITEM_BODY] = index;
        Require(!SetChrArmor(actor.get(), index) && smLoaderEnd == request + 1,
            "Duplicate remote equipment reloaded the body");
    }
    Require(!SetChrArmor(actor.get(), MAX_ITEM) &&
        !SetChrArmor(actor.get(), FindItemIndex(sinGP1 | sin01)),
        "Invalid/non-body remote equipment was accepted");
    actor->Close();
}
}

int RunArmorContentTests()
{
    using namespace Priston::Items;
    const auto clientRoot = std::filesystem::current_path();
    struct RestoreDirectory
    {
        std::filesystem::path path;
        ~RestoreDirectory() { std::error_code error; std::filesystem::current_path(path, error); }
    } restore{clientRoot};
    struct Expected
    {
        const char* code;
        int level, strength, talent, defense;
        float absorb;
        int specialDefense;
        float specialAbsorb;
    };
    const Expected expected[] = {
        {"DA126",103,224,90,470,29.1f,54,1.5f},
        {"DA127",108,232,90,500,31.8f,56,1.5f},
        {"DA128",118,240,90,530,34.5f,58,1.6f},
        {"DA129",123,248,95,660,37.2f,60,1.7f},
        {"DA301",130,256,95,1050,39.9f,62,1.8f},
        {"DA302",140,264,95,1440,42.6f,64,1.9f},
        {"DA303",165,364,100,1830,45.3f,66,2.0f},
        {"DA304",172,414,105,2230,55.3f,68,2.1f},
    };
    std::filesystem::current_path(clientRoot.parent_path() / "Server" / "GameServer" / "OpenItem");
    for (const auto& row : expected)
    {
        auto def = std::make_unique<sDEF_ITEMINFO>();
        std::string file = AssetPath(std::string(row.code) + ".txt");
        Require(DecodeItemInfo(file.data(), def.get()) != 0, "OpenItem cannot decode " + file);
        const int index = FindItemIndex(row.code);
        Require(index >= 0 && def->Item.CODE == sItem[index].CODE, "Unregistered armor " + file);
        Require(def->Item.Level == row.level && def->Item.Strength == row.strength &&
            def->Item.Talent == row.talent, "Armor requirements differ: " + file);
        Require(def->sDefence[0] == row.defense && def->sDefence[1] == row.defense + 20 &&
            std::abs(def->fAbsorb[0] - row.absorb) < .001f &&
            std::abs(def->fAbsorb[1] - (row.absorb + .399f)) < .002f,
            "Armor base range differs: " + file);
        Require(def->sSpecial_Defence[0] == row.specialDefense &&
            def->sSpecial_Defence[1] == row.specialDefense + 12 &&
            std::abs(def->fSpecial_Absorb[0] - row.specialAbsorb) < .001f,
            "Armor specialization differs: " + file);
        Require(std::strcmp(def->Item.ItemName, sItem[index].ItemNameIndex) == 0,
            "English item name override is missing: " + file);
        for (int roll = 0; roll < 128; ++roll)
        {
            sITEMINFO item{};
            Require(CreateDefItem(&item, def.get(), JOBCODE_MECHANICIAN) != 0,
                "Armor generation failed: " + file);
            Require(item.CODE == def->Item.CODE && item.Defence >= row.defense &&
                item.Defence <= row.defense + 20 && item.fAbsorb >= row.absorb - .001f &&
                item.fAbsorb <= row.absorb + .301f, "Generated armor stats are out of range: " + file);
            Require(item.fIncrease_Life == 0, "Set bonus was incorrectly granted as unconditional armor HP");
        }
    }
    auto synthetic = std::make_unique<sDEF_ITEMINFO>();
    std::string syntheticPath = AssetPath("da110.txt");
    Require(DecodeItemInfo(syntheticPath.data(), synthetic.get()) != 0, "DA110 decode failed");
    synthetic->Item.fAbsorb = synthetic->fAbsorb[0];
    Require(std::abs(GetItemAbsorb(&synthetic->Item) - 5.5f) < .001f,
        "DA110 absorption correction ignores the gameplay offset");

    std::filesystem::current_path(clientRoot);
    Priston::InitializeCpuFeatures();
    initSinCos();
    smSetMaterialTextureLoadMode(smMATERIAL_TEXTURE_LOAD_MODE::RenderResources);
    for (const auto& row : expected)
    {
        const auto& item = sItem[FindItemIndex(row.code)];
        Require(std::filesystem::exists(AssetPath(std::string("image/Sinimage/Items/Defense/it") + row.code + ".bmp")),
            std::string("Missing armor icon: ") + row.code);
        auto drop = std::make_unique<smPAT3D>();
        auto dropPath = AssetPath(std::string("image/Sinimage/Items/DropItem/it") + row.code + ".smd");
        Require(drop->LoadFile(dropPath.data()) != 0 && drop->nObj3d > 0, "Cannot load " + dropPath);
        VerifyTextures(*drop);
        for (int job = 1; job <= 8; ++job)
        {
            char filename[32];
            Require(FormatArmorAsset(ResolveArmorAppearance(item.CODE), job, filename, sizeof(filename)),
                "Cannot resolve equipped armor");
            std::string logical = std::string("char\\tmABCD\\") + filename;
            auto info = std::make_unique<smMODELINFO>();
            Require(smModelDecode(logical.data(), info.get()) != 0, "Cannot decode " + logical);
            auto meshPath = std::filesystem::path(info->szModelFile).replace_extension(".smd");
            auto resolvedMesh = AssetPath(meshPath.string());
            auto mesh = std::make_unique<smPAT3D>();
            Require(mesh->LoadFile(resolvedMesh.data()) != 0 && mesh->nObj3d > 0,
                "Cannot load equipped mesh " + resolvedMesh);
            VerifyTextures(*mesh);
        }
    }
    VerifyEquipmentTransitions();
    std::cout << "Eight armor definitions, item generation, 64 equipped meshes, drop models, textures and knight equip/reset transitions passed.\n";
    return 0;
}
