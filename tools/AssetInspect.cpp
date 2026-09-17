#include "core/CpuFeatures.h"
#include "smLib3d/smd3d.h"
#include "smLib3d/smFileFormat.h"
#include "smLib3d/ModelIndex.h"
#include "Assets/AssetFormat.h"
#include "Assets/AssetIO.h"

#include <iostream>
#include <memory>
#include <string>

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 4)
    {
        std::cerr << "Usage: PristonAssetInspect FILE\n"
                  << "       PristonAssetInspect index FILE [LEGACY_LOGICAL_PATH]\n";
        return 2;
    }
    const bool index = argc >= 3 && std::string(argv[1]) == "index";
    if (!index && argc != 2)
    {
        std::cerr << "Pass an asset path, or use index FILE [LEGACY_LOGICAL_PATH]\n";
        return 2;
    }
    const std::string input = index ? argv[2] : argv[1];
    const auto path = Priston::Platform::ResolveCaseInsensitivePath(Priston::Platform::NormalizeAssetPath(input.c_str()));
    if (index)
    {
        auto info = std::make_unique<smMODELINFO>();
        std::string error;
        if (!Priston::Legacy::ReadModelIndex(path, argc == 4 ? argv[3] : input, *info, error))
        {
            std::cerr << error << '\n';
            return 1;
        }
        std::cout << "Model index loaded: " << info->MotionCount << " motions, model=" << info->szModelFile << '\n';
        return 0;
    }
    const auto format = Priston::Assets::InspectFile(path);
    std::cout << "Header version " << format.major << '.' << format.minor << '\n';
    if (format.kind == Priston::Assets::AssetKind::Mesh || format.kind == Priston::Assets::AssetKind::Skeleton)
    {
        std::string error;
        bool loaded = false;
        if (format.kind == Priston::Assets::AssetKind::Mesh)
        {
            Priston::Assets::MeshAsset mesh;
            loaded = Priston::Assets::LoadMesh(path, mesh, error);
            if (loaded)
            {
                std::cout << "Versioned mesh loaded: " << mesh.vertices.size() << " vertices\n";
            }
        }
        else
        {
            Priston::Assets::SkeletonAsset skeleton;
            loaded = Priston::Assets::LoadSkeleton(path, skeleton, error);
            if (loaded)
            {
                std::cout << "Versioned skeleton loaded: " << skeleton.joints.size() << " joints\n";
            }
        }
        if (!loaded)
        {
            std::cerr << error << '\n';
        }
        return loaded ? 0 : 1;
    }
    if (format.kind == Priston::Assets::AssetKind::Unknown)
    {
        std::cerr << "Unrecognized or truncated asset header\n";
        return 1;
    }
    Priston::InitializeCpuFeatures();
    initSinCos();
    Priston::LegacyLoadScope load;
    std::cout << Priston::GetCpuFeatureSummary() << '\n';
    std::string legacyPath = path;
    if (format.kind == Priston::Assets::AssetKind::LegacyStage)
    {
        auto stage = std::make_unique<smSTAGE3D>();
        if (!stage->LoadFile(legacyPath.data()))
        {
            std::cerr << "Could not load stage\n";
            return 1;
        }
        std::cout << "Stage loaded: " << stage->nVertex << " vertices, " << stage->nFace << " faces\n";
    }
    else
    {
        auto model = std::make_unique<smPAT3D>();
        if (!model->LoadFile(legacyPath.data()))
        {
            std::cerr << "Could not load model\n";
            return 1;
        }
        std::cout << "Model loaded: " << model->nObj3d << " objects\n";
    }
    return 0;
}
