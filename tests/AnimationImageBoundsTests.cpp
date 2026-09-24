#include <windows.h>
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
#include "assets/animation/HoAnimData.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }

namespace
{
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}
struct Fixtures
{
    std::filesystem::path directory;
    Fixtures()
    {
        directory = std::filesystem::temp_directory_path() /
            ("priston-animation-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        Require(std::filesystem::create_directory(directory), "could not create fixture directory");
        InitMaterial();
    }
    ~Fixtures()
    {
        CloseMaterial();
        std::error_code error;
        std::filesystem::remove_all(directory, error);
    }
    std::string File(const char* name, int count)
    {
        auto path = directory / name;
        std::ofstream file(path);
        file << "[IMAGE]\nName=valid.BMP\nCount=" << count << '\n';
        return path.string();
    }
};
}

int main()
{
    try
    {
        Fixtures fixtures;
        HoAnimImageData image;
        auto valid = fixtures.File("valid.ini", 2);
        Require(image.Load(valid.data()) == TRUE, "valid animation did not load");
        Require(image.GetAnimationCount() == 2, "valid animation count changed");
        const int index = image.GetMaterialNum();
        Require(std::string(smMaterial[index].smAnimTexture[0]->Name) == "valid1.bmp",
                "legacy lowercase frame filename changed");
        const DWORD materialCount = smMaterialGroup->MaterialCount;
        for(int count : {0, 31})
        {
            auto path = fixtures.File(count == 0 ? "zero.ini" : "overflow.ini", count);
            Require(image.Load(path.data()) == FALSE, "invalid count was not propagated through the INI loader");
            Require(image.GetMaterialNum() == index && image.GetAnimationCount() == 2,
                    "failed reload replaced the working animation");
            Require(smMaterialGroup->MaterialCount == materialCount, "failed reload consumed a material slot");
        }
        smMaterialGroup->MaxMaterial = static_cast<int>(materialCount);
        Require(image.Load(valid.data()) == FALSE, "material capacity failure was not propagated");
        Require(image.GetMaterialNum() == index, "capacity failure replaced the working animation");
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
