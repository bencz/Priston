#include "FixedNpcFile.h"

#include "platform/Platform.h"
#include "compat/render/GameRenderDevice.h"
#include "network/transport/smwsock.h"
#include "network/protocol/smPacket.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace Priston::Server::FixedNpcFile
{
namespace
{
constexpr std::size_t LegacyCharacterInfoSize = 464;
constexpr std::size_t LegacyPointerOffset = 328;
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
static_assert(offsetof(smCHAR_INFO, lpMonInfo) == LegacyPointerOffset,
              "Update SPC conversion when smCHAR_INFO fields before lpMonInfo change");
static_assert(NativeTailOffset == LegacyTailOffset + 4,
              "The native smCHAR_INFO tail must follow its 64-bit pointer");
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
    std::memcpy(nativeCharacter,
                source.character.data(),
                LegacyPointerOffset);
    destination.smCharInfo.lpMonInfo = nullptr;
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
    std::memcpy(destination.character.data(),
                nativeCharacter,
                LegacyPointerOffset);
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
