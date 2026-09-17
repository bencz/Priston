#include "core/CpuFeatures.h"
#include "smLib3d/smd3d.h"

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
    smSetMaterialTextureLoadMode(smMATERIAL_TEXTURE_LOAD_MODE::SimulationMetadata);

    for(int index = 1; index < argc; ++index)
    {
        smPAT3D pattern;
        if(!pattern.LoadFile(argv[index], nullptr))
        {
            std::cerr << "Could not load pattern: " << argv[index] << '\n';
            return 1;
        }
    }
    return 0;
}
