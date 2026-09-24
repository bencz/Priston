#include <smLib3d/Library.h>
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

#include <cstdio>
#include <memory>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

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

// Repeated channels and premature EOF exercise native token/mesh scratch and
// exception cleanup without textures, a graphics context, or installed assets.
const char* scratch =
    "*NODE_NAME \"memory-fixture\"\n"
    "*MESH_NUMVERTEX 0\n*MESH_NUMFACES 0\n"
    "*MESH_NUMTVERTEX 2\n*MESH_TVERTLIST { *MESH_TVERT 0 0 0 0 *MESH_TVERT 1 1 0 0 }\n"
    "*MESH_MAPPINGCHANNEL 2 { *MESH_NUMTVERTEX 2\n"
    " *MESH_TVERTLIST { *MESH_TVERT 0 0 0 0 *MESH_TVERT 1 1 0 0 } }\n"
    "*MESH_MAPPINGCHANNEL 2 { *MESH_NUMTVERTEX 3\n"
    " *MESH_TVERTLIST { *MESH_TVERT 0 0 0 0 *MESH_TVERT 1 1 0 0 *MESH_TVERT 2 0 1 0 } }\n"
    "*MESH_NUMCVERTEX 2\n*MESH_NUMCVFACES 0\n"
    "*MESH_CVERTLIST { *MESH_VERTCOL 0 1 1 1 *MESH_VERTCOL 1 1 1 1 }\n*MESH_CFACELIST {}\n";

}

int main()
{
    try
    {
        Priston::InitializeCpuFeatures();
        initSinCos();
        const auto path = std::filesystem::temp_directory_path() /
            ("priston-truncated-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".ase");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
        } cleanup{path};
        {
            std::ofstream file(path);
            file << "*3DSMAX_ASCIIEXPORT 200\n*GEOMOBJECT {\n" << scratch;
        }
        bool rejected = false;
        try
        {
            smLib3d::LoadOptions options;
            options.migration = smLib3d::MigrationPolicy::ReadOnly;
            options.migrateTextures = false;
            smLib3d::Load(path, options);
        }
        catch (const smLib3d::Error &) { rejected = true; }
        Require(rejected, "truncated model must fail without retaining parser scratch or an open file");
        for(bool complete : {true, false})
        {
            // Native terrain parses the complete ASE block and owns its token
            // and mesh scratch through exceptions, including premature EOF.
            const auto streams = std::string(scratch).substr(std::string(scratch).find("*MESH_NUMVERTEX"));
            const auto source = std::string("*3DSMAX_ASCIIEXPORT 200\n*GEOMOBJECT {\n*NODE_NAME \"memory-fixture\"\n*MESH {\n") +
                streams + (complete ? "}\n}\n" : "");
            for (const auto kind : {smLib3d::AssetKind::Model, smLib3d::AssetKind::Stage})
            {
                bool accepted = false;
                try
                {
                    const auto asset = smLib3d::ImportAse(source, kind, nullptr, {},
                        kind == smLib3d::AssetKind::Stage ? smLib3d::ImportRole::Stage : smLib3d::ImportRole::Model);
                    accepted = true;
                    for (const auto &mesh : asset.meshes)
                        Require(mesh.positions.empty() && mesh.indices.empty(), "empty ASE fixture acquired geometry");
                }
                catch (const smLib3d::Error &) { if (complete) throw; }
                Require(accepted == complete, "native ASE EOF behavior changed");
            }
        }
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
