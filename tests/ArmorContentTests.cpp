#include "common.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "game/actors/playmodel.h"
#include "ArmorFixtures.h"
#include "smLib3d/ModelIndex.h"
#include "core/CpuFeatures.h"

#include <cmath>
#include <cstdio>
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
}

int RunArmorContentTests()
{
    const auto clientRoot = std::filesystem::current_path();
    struct RestoreDirectory
    {
        std::filesystem::path path;
        ~RestoreDirectory() { std::error_code error; std::filesystem::current_path(path, error); }
    } restore{clientRoot};
    const auto& expected = ArmorFixtures::Added;
    std::filesystem::current_path(clientRoot.parent_path() / "Server" / "GameServer" / "OpenItem");
    for (const auto& row : expected)
    {
        auto def = std::make_unique<sDEF_ITEMINFO>();
        std::string file = AssetPath(std::string(row.category) + ".txt");
        Require(DecodeItemInfo(file.data(), def.get()) != 0, "OpenItem cannot decode " + file);
        const int index = GetSinItemNumFromCode(row.code);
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
        const auto& item = sItem[GetSinItemNumFromCode(row.code)];
        Require(std::filesystem::exists(AssetPath(std::string("image/Sinimage/Items/Defense/it") + row.category + ".bmp")),
            std::string("Missing armor icon: ") + row.category);
        auto drop = std::make_unique<smPAT3D>();
        auto dropPath = AssetPath(std::string("image/Sinimage/Items/DropItem/it") + row.category + ".smd");
        Require(drop->LoadFile(dropPath.data()) != 0 && drop->nObj3d > 0, "Cannot load " + dropPath);
        VerifyTextures(*drop);
        const char* prefixes[] = {"A", "B", "C", "D", "mA", "mB"};
        for (int job = 0; job < 6; ++job)
        {
            char filename[32];
            std::snprintf(filename, sizeof(filename), "%s%03d.ini", prefixes[job], row.asset);
            const int slot = (item.CODE & sinITEM_MASK3) >> 8;
            Require(lstrcmpi(szArmorNumFile[job][slot], filename) == 0 &&
                lstrcmpi(szArmorNumFile_Comic[job][slot], filename) == 0, "Incorrect restored armor table mapping");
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
    std::cout << "Eight armor definitions, item generation, 48 equipped meshes, drop models and textures passed.\n";
    return 0;
}
