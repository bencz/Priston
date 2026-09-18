#include "smLib3d/ModelIndex.h"
#include "platform/Platform.h"
#include "smLib3d/smType.h"

#include <cstdio>
#include <filesystem>
#include <memory>
#include <algorithm>

int main(int argc, char** argv)
{
    if(argc != 3)
        return 2;

    const auto model = std::make_unique<smMODELINFO>();
    const auto size = std::filesystem::file_size(argv[1]);
    if(!Priston::ModelIndex::Read(argv[1], size, *model))
        return 1;

    // M1Bip is the actual Mechanician animation index. The extended INX
    // stores 52 little-endian 16-bit item indices in its 104-byte field.
    // Releases insert motions and extend weapon lists. Find the claw binding
    // semantically instead of requiring a particular catalog's row numbers.
    bool clawFound = false, wildcardFound = false;
    for (unsigned i = 0; i < model->MotionCount; ++i)
    {
        const auto& motion = model->MotionInfo[i];
        wildcardFound |= motion.ItemCodeCount == 1 && motion.ItemCodeList[0] == 0xFFFF;
        if (motion.State == 0x100 && (motion.dwJobCodeBit & 0x2) && motion.MapPosition == 2 &&
            motion.ItemCodeCount >= 7 && motion.ItemCodeList[0] == 15 &&
            motion.ItemCodeList[1] == 16 && motion.ItemCodeList[6] == 23)
            clawFound = true;
    }
    const bool valid = clawFound && wildcardFound;
    const auto original = std::make_unique<smMODELINFO>();
    const auto originalSize = std::filesystem::file_size(argv[2]);
    const bool originalValid = Priston::ModelIndex::Read(argv[2], originalSize, *original) &&
                               original->MotionCount > 0;
    if(!valid || !originalValid)
        std::fprintf(stderr, "Legacy or Mechanician animation indices were decoded incorrectly\n");
    return valid && originalValid ? 0 : 1;
}
