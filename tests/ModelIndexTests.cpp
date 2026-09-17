#include "smLib3d/ModelIndex.h"
#include "platform/Platform.h"
#include "smLib3d/smType.h"

#include <cstdio>
#include <filesystem>
#include <memory>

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
    const auto& claw = model->MotionInfo[61];
    const bool valid = model->MotionCount == 159 &&
                       claw.State == 0x100 &&
                       claw.ItemCodeCount == 28 &&
                       claw.ItemCodeList[0] == 15 &&
                       claw.ItemCodeList[1] == 16 &&
                       claw.ItemCodeList[6] == 23 &&
                       claw.ItemCodeList[27] == 234 &&
                       (claw.dwJobCodeBit & 0x2) != 0 &&
                       claw.MapPosition == 2 &&
                       model->MotionInfo[46].ItemCodeList[0] == 0xFFFF;
    const auto original = std::make_unique<smMODELINFO>();
    const auto originalSize = std::filesystem::file_size(argv[2]);
    const bool originalValid = Priston::ModelIndex::Read(argv[2], originalSize, *original) &&
                               original->MotionCount > 0;
    if(!valid || !originalValid)
        std::fprintf(stderr, "Legacy or Mechanician animation indices were decoded incorrectly\n");
    return valid && originalValid ? 0 : 1;
}
