#include "app/HoLinkHeader.h"
#include "presentation/effects/HoNewParticleLinkHeader.h"

#include <filesystem>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace
{
void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

struct MaterialScope
{
    smMATERIAL_GROUP* previous = smMaterialGroup;
    smMATERIAL_GROUP group{200};
    MaterialScope() { smMaterialGroup = &group; }
    ~MaterialScope() { smMaterialGroup = previous; }
};
}

int RunParticleResourceTests()
{
    MaterialScope materials;
    HoNewParticleResMgr resources;
    // The updated release has 173 particle textures, exceeding the old 150 limit.
    for (int index = 0; index < 173; ++index)
    {
        const auto name = "release-" + std::to_string(index) + ".bmp";
        const int material = resources.AddTexture(name.c_str());
        Require(material == index, "Release particle texture was replaced by another material");
        const auto& entry = materials.group.smMaterial[material];
        Require(entry.BlendType == SMMAT_BLEND_LAMP && entry.smTexture[0],
            "Particle lost its emissive material or texture");
    }
    Require(resources.AddTexture("RELEASE-12.BMP") == 12,
        "Existing particle texture was not reused after preload exceeded 150");
    Require(materials.group.MaterialCount == 173, "Case-insensitive lookup allocated a duplicate material");
    Require(resources.AddTexture(std::string(300, 'x').c_str()) == -1,
        "Oversized texture name was accepted");
    Require(resources.AddTexture("after-error.tga") == 173,
        "Failed texture creation poisoned the resource cache");
    materials.group.MaxMaterial = static_cast<int>(materials.group.MaterialCount);
    Require(resources.AddTexture("exhausted.bmp") == -1, "Material exhaustion aliased a valid material");
    Require(resources.AddTexture("release-12.bmp") == 12, "Full material table prevents cache lookup");
    materials.group.MaxMaterial = 200;
    Require(resources.AddTexture("exhausted.bmp") == 174, "Failed resource cannot be retried");
    Require(resources.AddTexture(nullptr) == -1 && resources.AddTexture("") == -1,
        "Empty texture name was accepted");
    Require(resources.SearchingAddTexture("missing-particle-folder/*.*") == FALSE,
        "Missing particle directory was treated as a successful preload");
    {
        namespace fs = std::filesystem;
        const auto root = fs::temp_directory_path() /
            ("priston-particles-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        struct Cleanup
        {
            fs::path path;
            ~Cleanup() { std::error_code error; fs::remove_all(path, error); }
        } cleanup{root};
        fs::create_directories(root / "directory.bmp");
        for (int index = 0; index < 173; ++index)
            std::ofstream(root / ("preload-" + std::to_string(index) + (index % 2 ? ".TGA" : ".bmp"))).put('x');
        std::ofstream(root / "Thumbs.db").put('x');
        std::ofstream(root / "README").put('x');
        MaterialScope preloadMaterials;
        HoNewParticleResMgr preload;
        Require(preload.SearchingAddTexture((root / "*.*").string().c_str()) == TRUE,
            "Release-sized preload failed");
        Require(preloadMaterials.group.MaterialCount == 173, "Preload included non-texture files");
        const auto count = preloadMaterials.group.MaterialCount;
        const int reused = preload.AddTexture("preload-1.tga");
        Require(reused >= 0 && preloadMaterials.group.MaterialCount == count,
            "Preloaded texture cannot be reused");
    }
    std::cout << "Particle texture capacity, reuse and failure recovery passed.\n";
    return 0;
}
