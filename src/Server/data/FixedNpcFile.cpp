#include "FixedNpcFile.h"

#include "platform/Platform.h"
#include "render/bridge/GameRenderDevice.h"
#include "network/transport/smwsock.h"
#include "network/protocol/smPacket.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

namespace Priston::Server::FixedNpcFile
{
namespace
{
constexpr std::size_t LegacyCharacterInfoSize = 464;
// The original file's 4-byte monster pointer slot; smCHAR_INFO keeps a definition index there, which an NPC
// file never sets.
constexpr std::size_t LegacyPointerOffset = 328;
// The original file holds life, mana and stamina (current and maximum) as six shorts, which the native
// smCHAR_INFO widened to ints; the fields before and after them keep their bytes.
constexpr std::size_t VitalsOffset = 292;
constexpr std::size_t LegacyVitalsEnd = VitalsOffset + 6 * sizeof(std::int16_t);
constexpr std::size_t NativeVitalsEnd = VitalsOffset + 6 * sizeof(std::int32_t);
constexpr std::size_t LegacyPointerSize = 4;
constexpr std::size_t NativeTailOffset = offsetof(smCHAR_INFO, Brood);
constexpr std::size_t LegacyTailOffset = LegacyPointerOffset + LegacyPointerSize;
constexpr std::size_t CharacterTailSize = LegacyCharacterInfoSize - LegacyTailOffset;
constexpr std::int32_t LegacyRecordSize = 504;

struct LegacyTransPlayerInfo
{
    std::int32_t size;
    std::int32_t code;
    std::array<std::byte, LegacyCharacterInfoSize> character;
    std::uint32_t objectSerial;
    std::int32_t x;
    std::int32_t y;
    std::int32_t z;
    std::int32_t ax;
    std::int32_t ay;
    std::int32_t az;
    std::int32_t state;
};

static_assert(sizeof(LegacyTransPlayerInfo) == LegacyRecordSize,
              "The original SPC record is a fixed 504-byte format");
static_assert(offsetof(smCHAR_INFO, Life) == VitalsOffset && offsetof(smCHAR_INFO, Life_Regen) == NativeVitalsEnd &&
              offsetof(smCHAR_INFO, Money) + sizeof(int) == LegacyPointerOffset + (NativeVitalsEnd - LegacyVitalsEnd) &&
              NativeTailOffset == offsetof(smCHAR_INFO, MonsterDefinition) + sizeof(int),
              "Update SPC conversion when smCHAR_INFO fields before MonsterDefinition change");
static_assert(sizeof(smCHAR_INFO) >= NativeTailOffset + CharacterTailSize,
              "The native smCHAR_INFO is missing fields stored in SPC files");

struct FileCloser
{
    void operator()(FILE* file) const
    {
        if(file)
            std::fclose(file);
    }
};

bool HasTerminator(const char* value, std::size_t capacity)
{
    return std::memchr(value, '\0', capacity) != nullptr;
}

bool IsValid(const smTRNAS_PLAYERINFO& record)
{
    if(record.code == 0)
        return true;

    return HasTerminator(record.smCharInfo.szName,
                         sizeof(record.smCharInfo.szName)) &&
           HasTerminator(record.smCharInfo.szModelName,
                         sizeof(record.smCharInfo.szModelName)) &&
           HasTerminator(record.smCharInfo.szModelName2,
                         sizeof(record.smCharInfo.szModelName2));
}

void Decode(const LegacyTransPlayerInfo& source, smTRNAS_PLAYERINFO& destination)
{
    std::memset(&destination, 0, sizeof(destination));
    destination.size = source.code ? sizeof(smTRNAS_PLAYERINFO) : source.size;
    destination.code = source.code;

    auto* nativeCharacter = reinterpret_cast<std::byte*>(&destination.smCharInfo);
    std::memcpy(nativeCharacter, source.character.data(), VitalsOffset);
    std::int32_t* vitals[] = {destination.smCharInfo.Life, destination.smCharInfo.Mana, destination.smCharInfo.Stamina};
    for(std::size_t index = 0; index < 6; ++index)
    {
        std::int16_t value;
        std::memcpy(&value, source.character.data() + VitalsOffset + index * sizeof(value), sizeof(value));
        vitals[index / 2][index % 2] = value;
    }
    std::memcpy(nativeCharacter + NativeVitalsEnd,
                source.character.data() + LegacyVitalsEnd,
                LegacyPointerOffset - LegacyVitalsEnd);
    destination.smCharInfo.MonsterDefinition = 0;
    std::memcpy(nativeCharacter + NativeTailOffset,
                source.character.data() + LegacyTailOffset,
                CharacterTailSize);

    destination.dwObjectSerial = source.objectSerial;
    destination.x = source.x;
    destination.y = source.y;
    destination.z = source.z;
    destination.ax = source.ax;
    destination.ay = source.ay;
    destination.az = source.az;
    destination.state = source.state;
}

void Encode(const smTRNAS_PLAYERINFO& source, LegacyTransPlayerInfo& destination)
{
    destination = {};
    destination.size = source.code ? LegacyRecordSize : 0;
    destination.code = source.code;

    const auto* nativeCharacter =
        reinterpret_cast<const std::byte*>(&source.smCharInfo);
    std::memcpy(destination.character.data(), nativeCharacter, VitalsOffset);
    const std::int32_t* vitals[] = {source.smCharInfo.Life, source.smCharInfo.Mana, source.smCharInfo.Stamina};
    for(std::size_t index = 0; index < 6; ++index)
    {
        const auto value = static_cast<std::int16_t>(std::clamp<std::int32_t>(vitals[index / 2][index % 2],
            std::numeric_limits<std::int16_t>::min(), std::numeric_limits<std::int16_t>::max()));
        std::memcpy(destination.character.data() + VitalsOffset + index * sizeof(value), &value, sizeof(value));
    }
    std::memcpy(destination.character.data() + LegacyVitalsEnd,
                nativeCharacter + NativeVitalsEnd,
                LegacyPointerOffset - LegacyVitalsEnd);
    std::memcpy(destination.character.data() + LegacyTailOffset,
                nativeCharacter + NativeTailOffset,
                CharacterTailSize);

    destination.objectSerial = source.dwObjectSerial;
    destination.x = source.x;
    destination.y = source.y;
    destination.z = source.z;
    destination.ax = source.ax;
    destination.ay = source.ay;
    destination.az = source.az;
    destination.state = source.state;
}
}

bool Load(const char* path, smTRNAS_PLAYERINFO* records, std::size_t recordCount)
{
    if(!path || !records || recordCount == 0)
        return false;

    std::unique_ptr<FILE, FileCloser> file(Platform::OpenFile(path, "rb"));
    if(!file)
        return false;

    if(std::fseek(file.get(), 0, SEEK_END) != 0)
        return false;
    const long fileSize = std::ftell(file.get());
    if(fileSize < 0 ||
       static_cast<std::size_t>(fileSize) !=
           recordCount * sizeof(LegacyTransPlayerInfo) ||
       std::fseek(file.get(), 0, SEEK_SET) != 0)
        return false;

    std::vector<LegacyTransPlayerInfo> serialized(recordCount);
    if(std::fread(serialized.data(),
                  sizeof(LegacyTransPlayerInfo),
                  recordCount,
                  file.get()) != recordCount)
        return false;

    std::vector<smTRNAS_PLAYERINFO> decoded(recordCount);
    for(std::size_t index = 0; index < recordCount; ++index)
    {
        Decode(serialized[index], decoded[index]);
        if(!IsValid(decoded[index]))
            return false;
    }

    std::memcpy(records,
                decoded.data(),
                decoded.size() * sizeof(smTRNAS_PLAYERINFO));
    return true;
}

bool Save(const char* path,
          const smTRNAS_PLAYERINFO* records,
          std::size_t recordCount)
{
    if(!path || !records || recordCount == 0)
        return false;

    std::vector<LegacyTransPlayerInfo> serialized(recordCount);
    for(std::size_t index = 0; index < recordCount; ++index)
    {
        if(!IsValid(records[index]))
            return false;
        Encode(records[index], serialized[index]);
    }

    std::unique_ptr<FILE, FileCloser> file(Platform::OpenFile(path, "wb"));
    if(!file)
        return false;

    return std::fwrite(serialized.data(),
                       sizeof(LegacyTransPlayerInfo),
                       recordCount,
                       file.get()) == recordCount &&
           std::fflush(file.get()) == 0;
}
}
