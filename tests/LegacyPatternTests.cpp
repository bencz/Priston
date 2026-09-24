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
#include <smLib3d/Library.h>

#include <iostream>

// This headless fixture never performs collision or uploads render textures.
int CheckOtherPlayPosi(int, int, int) { return 0; }
DWORD GetSpeedSum(char*) { return 0; }

int main(int argc, char** argv)
{
    if(argc < 2)
        return 2;

    Priston::InitializeCpuFeatures();
    initSinCos();

    for(int index = 1; index < argc; ++index)
    {
        try
        {
            smLib3d::LoadOptions options;
            options.migration = smLib3d::MigrationPolicy::ReadOnly;
            options.migrateTextures = false;
            const auto asset = smLib3d::Load(argv[index], options).asset;
            if (asset.meshes.empty() || asset.materials.empty())
                throw smLib3d::Error("Pattern has no geometry or materials");
        }
        catch (const std::exception &error)
        {
            std::cerr << "Could not load pattern: " << argv[index] << ": " << error.what() << '\n';
            return 1;
        }
    }
    return 0;
}
