#include "Core/CpuFeatures.h"
#include "smLib3d/smd3d.h"
#include "smLib3d/smFileFormat.h"
#include "smLib3d/LegacyServices.h"
#include "smLib3d/ModelIndex.h"
#include "shared/serialization/BinaryReader.h"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <memory>

namespace
{
void Require(bool condition, const char *message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

bool Occupied(void *context, int x, int y, int z)
{
    return x == *static_cast<int *>(context) && y == 2 && z == 3;
}

void CheckBinaryWidths()
{
    const std::uint8_t bytes[] = {0xAB, 0xEF, 0xCD, 0xFF, 0xFF, 0x78, 0x56, 0x34, 0x12, 0, 0, 0, 0x80};
    Priston::Serialization::BinaryReader reader(bytes, sizeof(bytes));
    Require(reader.U8() == 0xAB && reader.U16() == 0xCDEF, "8/16-bit field width or byte order changed");
    Require(reader.I16() == -1 && reader.U32() == 0x12345678 && reader.I32() == INT32_MIN, "Unaligned signed/unsigned 32-bit decoding failed");
    bool rejected = false;
    try
    {
        reader.U8();
    }
    catch (const std::runtime_error &)
    {
        rejected = true;
    }
    Require(rejected, "Truncated binary field was accepted");
}

void CheckModelIndexWidths()
{
    for (const std::size_t itemCodes : {52u, 104u})
    {
        const std::size_t motionBytes = itemCodes + 68;
        std::vector<std::uint8_t> bytes(396 + 542 * motionBytes + 1648);
        auto store32 = [&](std::size_t offset, std::uint32_t value)
        {
            for (unsigned index = 0; index < 4; ++index)
            {
                bytes.at(offset + index) = static_cast<std::uint8_t>(value >> (8 * index));
            }
        };
        const std::size_t countOffset = 396 + 512 * motionBytes;
        store32(countOffset, 10);
        store32(192, 1);
        std::memcpy(bytes.data() + 196, "1234567890123456", 16);
        const auto checksum = Priston::Legacy::NameChecksum("fixture.inx");
        const auto encoded = ((checksum & 0xff00) << 16) | ((checksum & 0xff000000) >> 8) | ((checksum & 0xff) << 8) | ((checksum & 0xff0000) >> 16);
        store32(countOffset + 4, encoded);
        store32(396 + 36, static_cast<std::uint32_t>(itemCodes));
        bytes.at(396 + 40 + itemCodes - 1) = 0xFE;
        auto output = std::make_unique<smMODELINFO>();
        std::string error;
        Require(Priston::Legacy::DecodeModelIndex(bytes.data(), bytes.size(), "fixture.inx", *output, error), error.c_str());
        Require(output->MotionCount == 10 && output->MotionInfo[0].ItemCodeList[itemCodes - 1] == 0xFE, "INX record offsets changed across variants");
        Require(std::string(output->HighModel.szModelName[0]) == "1234567890123456", "Full-width INX LOD name was truncated or unterminated");
        if (itemCodes == 52)
        {
            Require(output->MotionInfo[0].ItemCodeList[52] == 0, "Original INX did not zero extended runtime fields");
        }
        output->MotionCount = 123;
        Require(!Priston::Legacy::DecodeModelIndex(bytes.data(), bytes.size() - 1, "fixture.inx", *output, error), "Truncated INX was accepted");
        Require(output->MotionCount == 123, "Failed INX decode modified the destination");
        store32(countOffset, 513);
        Require(!Priston::Legacy::DecodeModelIndex(bytes.data(), bytes.size(), "fixture.inx", *output, error), "Out-of-range INX count was accepted");
    }
}
}

int main()
{
    try
    {
        Priston::InitializeCpuFeatures();
        initSinCos();
        static_assert(sizeof(void *) == 8, "Tests must exercise the 64-bit runtime");
        static_assert(sizeof(smDFILE_HEADER) == 556 && sizeof(smDFILE_OBJINFO) == 40, "Legacy file headers changed");
        static_assert(sizeof(smFRAME_POS) == 16 && sizeof(smVERTEX) == 24, "Legacy nested records changed");
        CheckBinaryWidths();
        CheckModelIndexWidths();
        Require(fONE == 256 && wfONE == 32768 && ANGLE_360 == 4096, "Legacy units changed");
        Require(Priston::Legacy::NameChecksum("Abc") == 0x4E03018E, "Legacy checksum changed");
        Require(Priston::Legacy::NameChecksum("abc") == Priston::Legacy::NameChecksum("ABC"), "Checksum is no longer ASCII case insensitive");
        int occupiedX = 5;
        Priston::Legacy::SetPositionOccupancyQuery(Occupied, &occupiedX);
        Require(Priston::Legacy::IsPositionOccupied(5, 2, 3), "Engine lost game collision callback");
        Require(!Priston::Legacy::IsPositionOccupied(6, 2, 3), "Engine changed collision callback result");
        Priston::Legacy::SetPositionOccupancyQuery(nullptr, nullptr);
        Require(!Priston::Legacy::IsPositionOccupied(5, 2, 3), "Unregistered callback still active");
        smFMATRIX identity;
        smFIdentityMatrix(identity);
        smFMATRIX matrix = identity;
        matrix._41 = 12.25f;
        matrix._42 = -4.5f;
        matrix._43 = 2.0f;
        smFMATRIX result;
        smFMatrixMult(result, matrix, identity);
        Require(result._41 == matrix._41 && result._42 == matrix._42 && result._43 == matrix._43, "Matrix dispatch changed translation");
        std::cout << Priston::GetCpuFeatureSummary() << "\nEngine contracts passed\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
