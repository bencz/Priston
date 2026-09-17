#include "core/CpuFeatures.h"
#include "smLib3d/smd3d.h"
#include "smLib3d/ModelIndex.h"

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
        smSetMaterialTextureLoadMode(smMATERIAL_TEXTURE_LOAD_MODE::SimulationMetadata);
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
            smPAT3D pattern;
            auto* high = new smOBJ3D;
            std::strcpy(high->NodeName, "123456789012345H");
            pattern.AddObject(high);
            auto* low = new smOBJ3D;
            std::strcpy(low->NodeName, "123456789012345L");
            pattern.AddObject(low);
            Require(pattern.SelectModelGroup(info->HighModel), "Full-width group could not select its mesh");
            Require(pattern.IsObjectSelected(0) && !pattern.IsObjectSelected(1), "Full-width name matched the wrong mesh");
            std::memcpy(info->HighModel.szModelName[0], "123456789012345X", 16);
            Require(!pattern.SelectModelGroup(info->HighModel), "Unknown full-width name was accepted");
            Require(pattern.IsObjectSelected(0) && !pattern.IsObjectSelected(1), "Failed selection changed the active mesh");
            // Reproduce the legacy writer's 17-character name spanning unused
            // slots, and disallow that interpretation across an active slot.
            std::strcpy(high->NodeName, "Monthorncrowler-H");
            std::memset(info->HighModel.szModelName, 0, sizeof(info->HighModel.szModelName));
            std::memcpy(info->HighModel.szModelName, "Monthorncrowler-H", 17);
            Require(pattern.SelectModelGroup(info->HighModel), "Legacy name spanning unused slots rejected");
            info->HighModel.ModelNameCnt = 2;
            Require(!pattern.SelectModelGroup(info->HighModel), "Name consumed a second active slot");
            info->HighModel.ModelNameCnt = 1;
            std::memset(info->HighModel.szModelName, 'X', sizeof(info->HighModel.szModelName));
            Require(!pattern.SelectModelGroup(info->HighModel), "Unterminated unknown group name accepted");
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
            smPAT3D bones;
            auto bonePath = (root / "monthorncrowler.smb").string();
            Require(bones.LoadFile(bonePath.data()), "Real Thorn Crawler skeleton rejected");
            Require(bones.nObj3d == 18, "Thorn Crawler skeleton object count changed");
            smASE_SetPhysique(&bones);
            smPAT3D mesh;
            auto meshPath = (root / "monthorncrowler.smd").string();
            const bool loaded = mesh.LoadFile(meshPath.data());
            smASE_SetPhysique(nullptr);
            Require(loaded && mesh.nObj3d == 2, "Real Thorn Crawler mesh rejected");
            Require(mesh.SelectModelGroup(info->HighModel), "Thorn Crawler high detail mesh not selectable");
            Require(mesh.SelectModelGroup(info->DefaultModel), "Thorn Crawler default mesh not selectable");
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
