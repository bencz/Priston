#include <windows.h>
#include "serialization/LegacyRecordData.h"
#include "network/transport/smwsock.h"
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
#include "network/protocol/smPacket.h"
#include "persistence/characters/record.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

namespace
{
void Require(bool condition, const char* message)
{
    if(!condition)
        throw std::runtime_error(message);
}

std::unique_ptr<TRANS_RECORD_DATA> MakeRecord()
{
    auto record = std::make_unique<TRANS_RECORD_DATA>();
    std::memset(record.get(), 0, sizeof(*record));
    record->size = static_cast<int>(offsetof(TRANS_RECORD_DATA, Data) + 4);
    record->code = 0x12345678;
    std::memcpy(record->szHeader, "RECORD", 7);
    record->smCharInfo.lpMonInfo = reinterpret_cast<smCHAR_MONSTER_INFO*>(
        static_cast<std::uintptr_t>(0x123456789abcdef0ULL));
    record->smCharInfo.Brood = 0xA1B2C3D4;
    record->smCharInfo.Life[0] = 123456;
    record->smCharInfo.Life[1] = 2000000;
    record->smCharInfo.Mana[1] = 70000;
    record->smCharInfo.Stamina[1] = 40000;
    record->smCharInfo.Money = 0x0BADF00D;
    record->ThrowItemCount = 0;
    record->ItemCount = 0;
    record->ItemSubStart = 0;
    record->DataSize = 4;
    record->Data[0] = 1;
    record->Data[1] = 2;
    record->Data[2] = 3;
    record->Data[3] = 4;
    return record;
}

void StablePointerBoundary()
{
    auto first = MakeRecord();
    std::vector<std::uint8_t> encoded;
    Require(Priston::LegacyRecordData::Encode(*first, encoded), "record encode failed");
    Require(encoded.size() == Priston::LegacyRecordData::HeaderSize + 4, "legacy record size changed");
    constexpr std::size_t characterOffset = 16;
    Require(encoded[characterOffset + 340] == 0 && encoded[characterOffset + 341] == 0 &&
            encoded[characterOffset + 342] == 0 && encoded[characterOffset + 343] == 0,
            "runtime pointer leaked into legacy character bytes");
    std::uint32_t brood = 0;
    std::memcpy(&brood, encoded.data() + characterOffset + 344, sizeof(brood));
    Require(brood == 0xA1B2C3D4, "serialized character tail moved");
    std::int32_t vitals[6] = {};
    std::memcpy(vitals, encoded.data() + characterOffset + 292, sizeof(vitals));
    std::int32_t money = 0;
    std::memcpy(&money, encoded.data() + characterOffset + 336, sizeof(money));
    Require(vitals[0] == 123456 && vitals[1] == 2000000 && vitals[3] == 70000 && vitals[5] == 40000 &&
            money == 0x0BADF00D, "life, mana and stamina are not ints at character offset 292");

    auto second = MakeRecord();
    second->smCharInfo.lpMonInfo = reinterpret_cast<smCHAR_MONSTER_INFO*>(
        static_cast<std::uintptr_t>(0x0fedcba987654321ULL));
    std::vector<std::uint8_t> changed;
    Require(Priston::LegacyRecordData::Encode(*second, changed), "second record encode failed");
    Require(encoded == changed, "runtime pointer changed encoded record");

    auto roundTrip = std::make_unique<TRANS_RECORD_DATA>();
    Require(Priston::LegacyRecordData::Decode(encoded.data(), encoded.size(), *roundTrip),
            "record decode failed");
    Require(roundTrip->smCharInfo.lpMonInfo == nullptr &&
            roundTrip->smCharInfo.Brood == 0xA1B2C3D4 && roundTrip->smCharInfo.Life[1] == 2000000 &&
            roundTrip->smCharInfo.Money == 0x0BADF00D,
            "record round trip did not restore stable fields");
}

void RejectMalformedRecords()
{
    auto source = MakeRecord();
    std::vector<std::uint8_t> encoded;
    Require(Priston::LegacyRecordData::Encode(*source, encoded), "record encode failed");
    auto destination = std::make_unique<TRANS_RECORD_DATA>();
    Require(!Priston::LegacyRecordData::Decode(encoded.data(), encoded.size() - 1, *destination),
            "truncated record accepted");

    std::vector<std::uint8_t> bad = encoded;
    constexpr std::size_t itemCountOffset = 16 + Priston::LegacyRecordData::CharacterInfoSize + sizeof(sGAME_SAVE_INFO) +
                                             sizeof(sTHROW_ITEM_INFO) * THROW_ITEM_INFO_MAX + sizeof(std::int32_t);
    const std::int32_t invalid = RECORD_ITEM_MAX + 1;
    std::memcpy(bad.data() + itemCountOffset, &invalid, sizeof(invalid));
    Require(!Priston::LegacyRecordData::Decode(bad.data(), bad.size(), *destination),
            "invalid item count accepted");
}
}

int main()
{
    try
    {
        StablePointerBoundary();
        RejectMalformedRecords();
        std::cout << "Legacy record boundary checks passed\n";
        return 0;
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
