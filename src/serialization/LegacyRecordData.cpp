#include "LegacyRecordData.h"

#include "platform/Platform.h"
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
#include "network/transport/smwsock.h"
#include "game/actors/character.h"
#include "app/playmain.h"
#include "presentation/effects/particle.h"
#include "network/dispatch/netplay.h"
#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"
#include "persistence/characters/record.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <memory>

namespace Priston::LegacyRecordData
{
namespace
{
// The record holds the fields before smCHAR_INFO::lpMonInfo (through Money), a 4-byte pointer slot, then the
// rest; the native pointer may follow Money after padding.
constexpr std::size_t LegacyPointerOffset = offsetof(smCHAR_INFO, Money) + sizeof(int);
constexpr std::size_t LegacyPointerSize = 4;
constexpr std::size_t LegacyCharacterTailOffset = LegacyPointerOffset + LegacyPointerSize;
constexpr std::size_t NativeCharacterTailOffset = offsetof(smCHAR_INFO, Brood);
constexpr std::size_t CharacterTailSize = CharacterInfoSize - LegacyCharacterTailOffset;

struct SerializedRecord
{
    std::int32_t size;
    std::int32_t code;
    char header[8];
    std::array<std::byte, CharacterInfoSize> character;
    sGAME_SAVE_INFO gameSaveInfo;
    sTHROW_ITEM_INFO throwItemInfo[THROW_ITEM_INFO_MAX];
    std::int32_t throwItemCount;
    std::int32_t itemCount;
    std::int32_t itemSubStart;
    std::int32_t dataSize;
    std::uint8_t data[sizeof(sRECORD_ITEM) * RECORD_ITEM_MAX];
};

static_assert(sizeof(std::int32_t) == 4);
static_assert(sizeof(sGAME_SAVE_INFO) == 512,
              "The player record format requires the original game-save layout");
static_assert(offsetof(sGAME_SAVE_INFO, SkillInfo) == 28 && sizeof(RECORD_SKILL) == 84,
              "The record keeps 20 skill slots at the original skill offset");
static_assert(offsetof(sGAME_SAVE_INFO, TotalSubExp_High) == 392 &&
              offsetof(sGAME_SAVE_INFO, TotalExp_High) == 396,
              "EXP total high words occupy the first two reserved save words");
static_assert(offsetof(sGAME_SAVE_INFO, ChangeJob5Quest) == 400,
              "The tier-5 quest progress follows the EXP total high words");
static_assert(sizeof(sTHROW_ITEM_INFO) == 12,
              "The player record format requires 12-byte throw-item entries");
static_assert(sizeof(sRECORD_ITEM) == 548,
              "The player record format requires 548-byte item entries");
static_assert(LegacyPointerOffset == 340 && offsetof(smCHAR_INFO, lpMonInfo) >= LegacyPointerOffset &&
              NativeCharacterTailOffset == offsetof(smCHAR_INFO, lpMonInfo) + sizeof(void*),
              "Update player-record conversion when smCHAR_INFO changes");
static_assert(sizeof(smCHAR_INFO) == 488,
              "tools/character_record.py walks the native structure for the record checksum");
static_assert(sizeof(smCHAR_INFO) >= NativeCharacterTailOffset + CharacterTailSize,
              "The native character structure is missing serialized fields");
static_assert(offsetof(SerializedRecord, data) == HeaderSize,
              "Record version 170 keeps its data at 1,788 bytes");
static_assert(sizeof(SerializedRecord) == Capacity,
              "Record version 170 holds 111,388 bytes");

struct FileCloser
{
    void operator()(FILE* file) const
    {
        if(file)
            std::fclose(file);
    }
};

bool ValidCounts(std::int32_t throwItemCount,
                 std::int32_t itemCount,
                 std::int32_t itemSubStart,
                 std::int32_t dataSize)
{
    return throwItemCount >= 0 && throwItemCount <= THROW_ITEM_INFO_MAX &&
           itemCount >= 0 && itemCount <= RECORD_ITEM_MAX &&
           itemSubStart >= 0 && itemSubStart <= itemCount &&
           dataSize >= 0 &&
           static_cast<std::size_t>(dataSize) <= sizeof(SerializedRecord::data);
}

bool ValidNative(const TRANS_RECORD_DATA& record)
{
    if(!ValidCounts(record.ThrowItemCount,
                    record.ItemCount,
                    record.ItemSubStart,
                    record.DataSize))
        return false;
    const std::size_t logicalSize = offsetof(TRANS_RECORD_DATA, Data) +
                                    static_cast<std::size_t>(record.DataSize);
    return record.size > 0 && static_cast<std::size_t>(record.size) == logicalSize &&
           logicalSize <= sizeof(record);
}

void DecodeCharacter(const std::array<std::byte, CharacterInfoSize>& source,
                     smCHAR_INFO& destination)
{
    std::memset(&destination, 0, sizeof(destination));
    auto* native = reinterpret_cast<std::byte*>(&destination);
    std::memcpy(native, source.data(), LegacyPointerOffset);
    destination.lpMonInfo = nullptr;
    std::memcpy(native + NativeCharacterTailOffset,
                source.data() + LegacyCharacterTailOffset,
                CharacterTailSize);
}

void EncodeCharacter(const smCHAR_INFO& source,
                     std::array<std::byte, CharacterInfoSize>& destination)
{
    destination.fill(std::byte{});
    const auto* native = reinterpret_cast<const std::byte*>(&source);
    std::memcpy(destination.data(), native, LegacyPointerOffset);
    std::memcpy(destination.data() + LegacyCharacterTailOffset,
                native + NativeCharacterTailOffset,
                CharacterTailSize);
}
}

bool Encode(const TRANS_RECORD_DATA& source,
            std::vector<std::uint8_t>& destination)
{
    destination.clear();
    if(!ValidNative(source))
        return false;

    SerializedRecord record{};
    record.size = static_cast<std::int32_t>(HeaderSize +
                                           static_cast<std::size_t>(source.DataSize));
    record.code = source.code;
    std::memcpy(record.header, source.szHeader, sizeof(record.header));
    EncodeCharacter(source.smCharInfo, record.character);
    record.gameSaveInfo = source.GameSaveInfo;
    std::copy(std::begin(source.ThrowItemInfo),
              std::end(source.ThrowItemInfo),
              std::begin(record.throwItemInfo));
    record.throwItemCount = source.ThrowItemCount;
    record.itemCount = source.ItemCount;
    record.itemSubStart = source.ItemSubStart;
    record.dataSize = source.DataSize;
    std::memcpy(record.data, source.Data, static_cast<std::size_t>(source.DataSize));

    destination.resize(static_cast<std::size_t>(record.size));
    std::memcpy(destination.data(), &record, destination.size());
    return true;
}

bool Decode(const void* source,
            std::size_t sourceSize,
            TRANS_RECORD_DATA& destination)
{
    if(!source || sourceSize < HeaderSize)
        return false;

    std::int32_t logicalSize = 0;
    std::memcpy(&logicalSize, source, sizeof(logicalSize));
    if(logicalSize < static_cast<std::int32_t>(HeaderSize) ||
       static_cast<std::size_t>(logicalSize) > Capacity ||
       static_cast<std::size_t>(logicalSize) > sourceSize)
        return false;

    SerializedRecord record{};
    std::memcpy(&record, source, static_cast<std::size_t>(logicalSize));
    if(!ValidCounts(record.throwItemCount,
                    record.itemCount,
                    record.itemSubStart,
                    record.dataSize) ||
       static_cast<std::size_t>(logicalSize) !=
           HeaderSize + static_cast<std::size_t>(record.dataSize))
        return false;

    std::memset(&destination, 0, sizeof(destination));
    destination.size = static_cast<int>(offsetof(TRANS_RECORD_DATA, Data) +
                                        static_cast<std::size_t>(record.dataSize));
    destination.code = record.code;
    std::memcpy(destination.szHeader, record.header, sizeof(record.header));
    DecodeCharacter(record.character, destination.smCharInfo);
    destination.GameSaveInfo = record.gameSaveInfo;
    std::copy(std::begin(record.throwItemInfo),
              std::end(record.throwItemInfo),
              std::begin(destination.ThrowItemInfo));
    destination.ThrowItemCount = record.throwItemCount;
    destination.ItemCount = record.itemCount;
    destination.ItemSubStart = record.itemSubStart;
    destination.DataSize = record.dataSize;
    std::memcpy(destination.Data, record.data, static_cast<std::size_t>(record.dataSize));
    return true;
}

bool Load(const char* path, TRANS_RECORD_DATA& destination)
{
    if(!path)
        return false;

    std::unique_ptr<FILE, FileCloser> file(Platform::OpenFile(path, "rb"));
    if(!file || std::fseek(file.get(), 0, SEEK_END) != 0)
        return false;
    const long length = std::ftell(file.get());
    if(length < 0 || std::fseek(file.get(), 0, SEEK_SET) != 0)
        return false;

    const std::size_t fileSize = static_cast<std::size_t>(length);
    if(fileSize < HeaderSize)
        return false;
    std::vector<std::uint8_t> bytes(std::min(fileSize, sizeof(TRANS_RECORD_DATA)));
    if(std::fread(bytes.data(), 1, bytes.size(), file.get()) != bytes.size())
        return false;

    // Development builds briefly wrote the native 64-bit layout. Read those
    // records once so their next save migrates them to the stable format.
    // Test this layout first: for small inventories its shifted count fields
    // can accidentally satisfy the legacy size checks and corrupt every field
    // after smCHAR_INFO::lpMonInfo by four bytes.
    if(bytes.size() >= offsetof(TRANS_RECORD_DATA, Data))
    {
        TRANS_RECORD_DATA native{};
        std::memcpy(&native, bytes.data(), bytes.size());
        native.smCharInfo.lpMonInfo = nullptr;
        if(ValidNative(native) &&
           static_cast<std::size_t>(native.size) <= bytes.size())
        {
            destination = native;
            return true;
        }
    }

    return Decode(bytes.data(), bytes.size(), destination);
}

bool Save(const char* path,
          const TRANS_RECORD_DATA& source,
          std::size_t minimumFileSize)
{
    if(!path)
        return false;

    std::vector<std::uint8_t> bytes;
    if(!Encode(source, bytes))
        return false;
    bytes.resize(std::max(bytes.size(), minimumFileSize), 0);

    std::unique_ptr<FILE, FileCloser> file(Platform::OpenFile(path, "wb"));
    return file &&
           std::fwrite(bytes.data(), 1, bytes.size(), file.get()) == bytes.size() &&
           std::fflush(file.get()) == 0;
}
}
