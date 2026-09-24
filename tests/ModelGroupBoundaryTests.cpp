#include "core/CpuFeatures.h"
#include "platform/Platform.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
#include "core/AngleTables.h"
#include "app/config/NetType.h"
#include "app/config/GameConfig.h"
#include "assets/models/ModelMetadata.h"
#include "render/bridge/GameRenderDevice.h"
#include "compat/render/GameFilterEffect.h"
#include "game/world/StageObjects.h"
#include "render/scene/RenderMath.h"
#include "core/GameMath.h"
#include "render/scene/ProjectedGeometry.h"
#include "assets/models/ModelIndex.h"
#include <smLib3d/Library.h>

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }

static void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

int main(int argc, char** argv)
{
    try
    {
        Priston::InitializeCpuFeatures();
        initSinCos();
        const auto path = std::filesystem::temp_directory_path() /
            ("priston-model-group-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".inx");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
        } cleanup{path};
        auto info = std::make_unique<smMODELINFO>();
        for (const auto size : {Priston::ModelIndex::LegacyFileSize52, Priston::ModelIndex::LegacyFileSize104})
        {
            std::vector<char> bytes(size, 0);
            bytes[192] = 1; // HighModel.ModelNameCnt in both disk layouts.
            std::memcpy(bytes.data() + 196, "123456789012345H", 16);
            // An adjacent full-width name must never become part of the first.
            std::memset(bytes.data() + 212, 'X', 16);
            const auto write = [&] {
                std::ofstream file(path, std::ios::binary | std::ios::trunc);
                file.write(bytes.data(), bytes.size());
            };
            write();
            Require(Priston::ModelIndex::Read(path.string().c_str(), size, *info), "16-byte group name rejected");
            Require(Priston::ModelIndex::MatchesGroupName(info->HighModel, 0, "123456789012345H"),
                "Full-width group could not select its mesh");
            Require(!Priston::ModelIndex::MatchesGroupName(info->HighModel, 0, "123456789012345L"),
                "Full-width name matched the wrong mesh");
            std::memcpy(info->HighModel.szModelName[0], "123456789012345X", 16);
            Require(!Priston::ModelIndex::MatchesGroupName(info->HighModel, 0, "123456789012345H"),
                "Unknown full-width name was accepted");
            // Reproduce the legacy writer's 17-character name spanning unused
            // slots, and disallow that interpretation across an active slot.
            std::memset(info->HighModel.szModelName, 0, sizeof(info->HighModel.szModelName));
            std::memcpy(info->HighModel.szModelName, "Monthorncrowler-H", 17);
            Require(Priston::ModelIndex::MatchesGroupName(info->HighModel, 0, "Monthorncrowler-H"),
                "Legacy name spanning unused slots rejected");
            info->HighModel.ModelNameCnt = 2;
            Require(!Priston::ModelIndex::MatchesGroupName(info->HighModel, 0, "Monthorncrowler-H"),
                "Name consumed a second active slot");
            info->HighModel.ModelNameCnt = 1;
            std::memset(info->HighModel.szModelName, 'X', sizeof(info->HighModel.szModelName));
            Require(!Priston::ModelIndex::MatchesGroupName(info->HighModel, 0, "Monthorncrowler-H"),
                "Unterminated unknown group name accepted");
            bytes[192] = 5;
            write();
            Require(!Priston::ModelIndex::Read(path.string().c_str(), size, *info), "Out-of-range group count accepted");
            bytes[192] = 1;
            std::memset(bytes.data(), 'X', 64);
            write();
            Require(!Priston::ModelIndex::Read(path.string().c_str(), size, *info), "Unterminated file path accepted");
            bytes.resize(size - 1);
            write();
            Require(!Priston::ModelIndex::Read(path.string().c_str(), size, *info), "Truncated index accepted");
        }
        if (argc == 2)
        {
            const auto root = std::filesystem::path(argv[1]);
            const auto index = root / "Monthorncrowler.inx";
            Require(Priston::ModelIndex::Read(index.string().c_str(), std::filesystem::file_size(index), *info), "Real Thorn Crawler index rejected");
            Require(info->MotionCount == 16, "Thorn Crawler motion count changed");
            smLib3d::LoadOptions options;
            options.migration = smLib3d::MigrationPolicy::ReadOnly;
            options.migrateTextures = false;
            options.role = smLib3d::ImportRole::Skeleton;
            const auto bones = smLib3d::Load(root / "monthorncrowler.smb", options).asset;
            Require(bones.nodes.size() == 18, "Thorn Crawler skeleton object count changed");
            options.role = smLib3d::ImportRole::Model;
            options.skeleton = root / "monthorncrowler.smb";
            const auto mesh = smLib3d::Load(root / "monthorncrowler.smd", options).asset;
            Require(mesh.meshes.size() == 2, "Real Thorn Crawler mesh rejected");
            for (const auto *group : {&info->HighModel, &info->DefaultModel})
            {
                bool selected = false;
                for (const auto &part : mesh.meshes)
                    for (int name = 0; name < group->ModelNameCnt; ++name)
                        selected |= Priston::ModelIndex::MatchesGroupName(*group, name, part.name.c_str());
                Require(selected, "Thorn Crawler detail group does not select native geometry");
            }
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
