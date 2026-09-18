#include "core/CpuFeatures.h"
#include "smLib3d/smd3d.h"
#include "smLib3d/smFileFormat.h"
#include "smLib3d/ModelIndex.h"
#include <algorithm>
#include <chrono>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }

namespace
{
void Require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
template<class T> void Write(std::ofstream& file, const T& value)
{
    file.write(reinterpret_cast<const char*>(&value), sizeof(value));
}
void Fixture(const std::filesystem::path& path, bool stage, bool newer)
{
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    smDFILE_HEADER header{};
    if (stage)
    {
        std::strcpy(header.szHeader, newer ? "SMD Stage data Ver 0.73" : "SMD Stage data Ver 0.72");
        header.MatCounter = 1;
        Write(file, header);
        auto record = std::make_unique<smSTAGE3D_FILE32>();
        record->nVertex = 3;
        record->nFace = 1;
        record->nTexLink = 1;
        record->TexLink = 0x1000;
        Write(file, *record);
        smMATERIAL_GROUP_FILE32 group{};
        group.MaterialCount = 1;
        Write(file, group);
        smMATERIAL_FILE32 material{};
        Write(file, material);
        for (int i = 0; i < 3; ++i)
        {
            smSTAGE_VERTEX_FILE32 vertex{};
            vertex.x = i == 1 ? 256 : 0;
            vertex.z = i == 2 ? 256 : 0;
            vertex.sDef_Color[0] = 127;
            Write(file, vertex);
        }
        smSTAGE_FACE_FILE32 face{};
        face.Vertex[1] = 1;
        face.Vertex[2] = 2;
        face.lpTexLink = 0x1000;
        Write(file, face);
        smTEXLINK_FILE32 uv{};
        uv.u[1] = 1.0f;
        uv.v[2] = 1.0f;
        Write(file, uv);
    }
    else
    {
        if (newer) std::memcpy(header.szHeader, Priston::LegacyFormat::ModelSignature, 24);
        else std::strcpy(header.szHeader, "SMD Model data Ver 0.62");
        header.ObjCounter = 1;
        Write(file, header);
        smDFILE_OBJINFO info{};
        std::strcpy(info.szNodeName, "fixture");
        info.ObjFilePoint = sizeof(header) + sizeof(info);
        info.Length = sizeof(smOBJ3D_FILE32) + sizeof(smVERTEX);
        Write(file, info);
        smOBJ3D_FILE32 object{};
        std::strcpy(object.NodeName, "fixture");
        object.nVertex = 1;
        Write(file, object);
        smVERTEX vertex{};
        vertex.x = 256;
        Write(file, vertex);
    }
}
bool Load(std::string path, bool stage)
{
    if (stage) return std::make_unique<smSTAGE3D>()->LoadFile(path.data()) != 0;
    return std::make_unique<smPAT3D>()->LoadFile(path.data()) != 0;
}
int Audit(const std::filesystem::path& root)
{
    unsigned passed = 0, failed = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root))
    {
        if (!entry.is_regular_file()) continue;
        auto extension = entry.path().extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return std::tolower(c); });
        if (extension != ".smd" && extension != ".smb" && extension != ".inx") continue;
        const auto path = entry.path().string();
        bool ok = false;
        if (extension == ".inx")
            ok = Priston::ModelIndex::Read(path.c_str(), entry.file_size(), *std::make_unique<smMODELINFO>());
        else
        {
            char signature[24]{};
            std::ifstream file(entry.path(), std::ios::binary);
            file.read(signature, sizeof(signature));
            if (file && (Priston::LegacyFormat::IsModel(signature) || Priston::LegacyFormat::IsStage(signature)))
                ok = Load(path, Priston::LegacyFormat::IsStage(signature));
        }
        if (ok) ++passed;
        else { ++failed; std::cout << "FAIL " << path << std::endl; }
    }
    std::cout << "Asset bodies loaded: " << passed << ", failed: " << failed << std::endl;
    return failed ? 1 : 0;
}
}
int main(int argc, char** argv)
{
    try
    {
        Priston::InitializeCpuFeatures();
        initSinCos();
        smSetMaterialTextureLoadMode(smMATERIAL_TEXTURE_LOAD_MODE::SimulationMetadata);
        if (argc == 3 && std::string(argv[1]) == "--audit") return Audit(argv[2]);
        const auto path = std::filesystem::temp_directory_path() /
            ("priston-asset-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".smd");
        struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code e; std::filesystem::remove(path, e); } } cleanup{path};
        for (bool stage : {false, true}) for (bool newer : {false, true})
        {
            Fixture(path, stage, newer);
            auto name = path.string();
            if (stage)
            {
                auto model = std::make_unique<smSTAGE3D>();
                Require(model->LoadFile(name.data()), "Supported stage rejected");
                Require(model->nVertex == 3 && model->nFace == 1 && model->Vertex[1].x == 256 &&
                    model->Face[0].lpTexLink == model->TexLink && model->TexLink[0].v[2] == 1.0f,
                    "Stage geometry/UV relocation changed");
            }
            else
            {
                auto model = std::make_unique<smPAT3D>();
                Require(model->LoadFile(name.data()) && model->nObj3d == 1 && model->obj3d[0]->Vertex[0].x == 256,
                    "Supported model geometry rejected");
            }
            std::filesystem::resize_file(path, std::filesystem::file_size(path) - 1);
            Require(!Load(name, stage), "Truncated asset accepted");
            Fixture(path, stage, newer);
            { std::fstream file(path, std::ios::in | std::ios::out | std::ios::binary); file.put('!'); }
            Require(!Load(name, stage), "Unknown signature accepted");
        }
        std::cout << "Legacy and fPT signatures, geometry and truncation checks passed.\n";
        return 0;
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
