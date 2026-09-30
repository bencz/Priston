#include "core/AngleTables.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "game/actors/playmodel.h"
#include "ArmorFixtures.h"
#include "assets/models/ModelIndex.h"
#include "core/CpuFeatures.h"
#include <smLib3d/Library.h>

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
    return Priston::Platform::NormalizeAssetPath(path.c_str());
}
void VerifyTextures(const smLib3d::Asset &mesh, const std::filesystem::path &directory)
{
    for (const auto &texture : mesh.textures)
    {
        Require(!texture.encodedImage.empty() || !smLib3d::ResolveTexturePath(texture.path, directory).empty(),
            "Missing armor texture: " + texture.path);
        if (!texture.opacityPath.empty())
            Require(!smLib3d::ResolveTexturePath(texture.opacityPath, directory).empty(),
                "Missing armor opacity texture: " + texture.opacityPath);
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
    for (const auto& row : expected)
    {
        const auto& item = sItem[GetSinItemNumFromCode(row.code)];
        Require(std::filesystem::exists(AssetPath(std::string("image/Sinimage/Items/Defense/it") + row.category + ".bmp")),
            std::string("Missing armor icon: ") + row.category);
        auto dropPath = AssetPath(std::string("image/Sinimage/Items/DropItem/it") + row.category + ".smd");
        smLib3d::LoadOptions options;
        options.migration = smLib3d::MigrationPolicy::ReadOnly;
        options.migrateTextures = false;
        options.role = smLib3d::ImportRole::Model;
        const auto drop = smLib3d::Load(dropPath, options);
        Require(!drop.asset.meshes.empty(), "Cannot load " + dropPath);
        VerifyTextures(drop.asset, std::filesystem::path(dropPath).parent_path());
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
            options.skeleton = AssetPath(info->szMotionFile);
            const auto mesh = smLib3d::Load(resolvedMesh, options);
            Require(!mesh.asset.meshes.empty(),
                "Cannot load equipped mesh " + resolvedMesh);
            VerifyTextures(mesh.asset, std::filesystem::path(resolvedMesh).parent_path());
        }
    }
    std::cout << "Eight armor definitions, item generation, 48 equipped meshes, drop models and textures passed.\n";
    return 0;
}
