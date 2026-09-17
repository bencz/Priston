#include "core/CpuFeatures.h"
#include "smLib3d/smd3d.h"

#include <cstdio>
#include <memory>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

FILE* ReadASE_GEOMOBJECT(FILE*, smOBJ3D*, char*);
FILE* smSTAGE3D_ReadASE_GEOMOBJECT(FILE*, smSTAGE3D*);

// No game simulation or render upload is needed by these parser fixtures.
class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }

namespace
{
void Require(bool condition, const char* message)
{
    if(!condition) throw std::runtime_error(message);
}

// Empty geometry still allocates UV/material/color scratch arrays in the actual
// legacy parsers. Repeated channels and premature EOF exercise replacement and
// error cleanup without requiring textures, a graphics context, or game assets.
const char* scratch =
    "*NODE_NAME \"memory-fixture\"\n"
    "*MESH_NUMVERTEX 0\n*MESH_NUMFACES 0\n"
    "*MESH_NUMTVERTEX 2\n*MESH_NUMTVERTEX 3\n"
    "*MESH_MAPPINGCHANNEL 2\n*MESH_NUMTVERTEX 2\n"
    "*MESH_NUMCVERTEX 2\n*MESH_NUMCVFACES 0\n";

FILE* Fixture(bool complete)
{
    FILE* file = std::tmpfile();
    Require(file != nullptr, "could not open temporary ASE fixture");
    std::fputs(scratch, file);
    if(complete) std::fputs("}\n", file);
    std::rewind(file);
    return file;
}
}

int main()
{
    try
    {
        Priston::InitializeCpuFeatures();
        initSinCos();
        smSetMaterialTextureLoadMode(smMATERIAL_TEXTURE_LOAD_MODE::SimulationMetadata);
        const auto path = std::filesystem::temp_directory_path() /
            ("priston-truncated-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".ase");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
        } cleanup{path};
        {
            std::ofstream file(path);
            file << "*GEOMOBJECT {\n" << scratch;
        }
        std::string filename = path.string();
        Require(smASE_Read(filename.data(), nullptr) == nullptr,
            "truncated model must fail without leaking its pattern or dereferencing a closed file");
        for(bool complete : {true, false})
        {
            auto object = std::make_unique<smOBJ3D>();
            FILE* file = Fixture(complete);
            FILE* result = ReadASE_GEOMOBJECT(file, object.get(), nullptr);
            if(result) std::fclose(result); // On premature EOF the parser closes it.
            Require((result != nullptr) == complete, "model EOF behavior changed");
            Require(object->nVertex == 0 && object->nFace == 0, "model fixture acquired geometry");

            auto stage = std::make_unique<smSTAGE3D>();
            file = Fixture(complete);
            result = smSTAGE3D_ReadASE_GEOMOBJECT(file, stage.get());
            if(result) std::fclose(result);
            Require((result != nullptr) == complete, "stage EOF behavior changed");
            Require(stage->nVertex == 0 && stage->nFace == 0, "stage fixture acquired geometry");
        }
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
