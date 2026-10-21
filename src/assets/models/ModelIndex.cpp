#include "ModelIndex.h"

#include "platform/Platform.h"
#include "ModelMetadata.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <limits>
#include <memory>

namespace Priston::ModelIndex
{
bool MatchesGroupName(const _MODELGROUP& group, int index, const char* candidate)
{
    if (!candidate || group.ModelNameCnt < 1 || group.ModelNameCnt > 4 || index < 0 || index >= group.ModelNameCnt)
        return false;
    const auto slotBytes = sizeof(group.szModelName[index]);
    char name[sizeof(group.szModelName) + 1]{};
    std::memcpy(name, group.szModelName[index], slotBytes);
    if (!name[0]) return false;
    if (_stricmp(name, candidate) == 0) return true;
    if (index != group.ModelNameCnt - 1 || std::memchr(name, 0, slotBytes)) return false;
    const auto remaining = sizeof(group.szModelName) - index * slotBytes;
    std::memcpy(name, reinterpret_cast<const char*>(group.szModelName) + index * slotBytes, remaining);
    return std::memchr(name, 0, remaining) && _stricmp(name, candidate) == 0;
}

namespace
{
template<typename ItemCode, std::size_t MotionToolCount>
struct LegacyMotionInfo
{
    std::uint32_t State;
    std::uint32_t MotionKeyWord_1;
    std::uint32_t StartFrame;
    std::uint32_t MotionKeyWord_2;
    std::uint32_t EndFrame;
    std::uint32_t EventFrame[4];
    std::int32_t ItemCodeCount;
    ItemCode ItemCodeList[MotionToolCount];
    std::uint32_t dwJobCodeBit;
    std::uint8_t SkillCodeList[MOTION_SKIL_MAX];
    std::int32_t MapPosition;
    std::uint32_t Repeat;
    std::int8_t KeyCode;
    std::uint8_t KeyCodePadding[3];
    std::int32_t MotionFrame;
};

struct LegacyModelGroup
{
    std::int32_t ModelNameCnt;
    char szModelName[4][16];
};

template<typename ItemCode, std::size_t MotionToolCount>
struct LegacyModelInfo
{
    char szModelFile[64];
    char szMotionFile[64];
    char szSubModelFile[64];
    LegacyModelGroup HighModel;
    LegacyModelGroup DefaultModel;
    LegacyModelGroup LowModel;
    LegacyMotionInfo<ItemCode, MotionToolCount> MotionInfo[MOTION_INFO_MAX];
    std::uint32_t MotionCount;
    std::uint32_t FileTypeKeyWord;
    std::uint32_t LinkFileKeyWord;
    char szLinkFile[64];
    char szTalkLinkFile[64];
    char szTalkMotionFile[64];
    LegacyMotionInfo<ItemCode, MotionToolCount> TalkMotionInfo[TALK_MOTION_INFO_MAX];
    std::uint32_t TalkMotionCount;
    std::int32_t NpcMotionRate[NPC_MOTION_INFO_MAX];
    std::int32_t NpcMotionRateCnt[100];
    std::int32_t TalkMotionRate[TALK_MOTION_INFO_MAX];
    std::int32_t TalkMotionRateCnt[TALK_MOTION_FILE_MAX][100];
};

using LegacyMotionInfo52 = LegacyMotionInfo<std::uint8_t, 52>;
using LegacyMotionInfo104 = LegacyMotionInfo<std::uint16_t, 52>;
using LegacyModelInfo52 = LegacyModelInfo<std::uint8_t, 52>;
using LegacyModelInfo104 = LegacyModelInfo<std::uint16_t, 52>;

static_assert(sizeof(LegacyMotionInfo52) == 120,
              "The original 52-byte INX motion record must remain 120 bytes");
static_assert(sizeof(LegacyMotionInfo104) == 172,
              "The extended 52-word INX motion record must remain 172 bytes");
static_assert(sizeof(LegacyModelInfo52) == LegacyFileSize52,
              "The original 52-tool INX model record must remain 67,084 bytes");
static_assert(sizeof(LegacyModelInfo104) == LegacyFileSize104,
              "The extended 52-word INX model record must remain 95,268 bytes");
static_assert(sizeof(smMOTIONINFO) == sizeof(LegacyMotionInfo104),
              "The runtime motion layout must preserve every 16-bit item index");
static_assert(sizeof(smMODELINFO) == LegacyFileSize104,
              "The runtime model layout must preserve the extended INX format");

struct FileCloser
{
    void operator()(FILE* file) const
    {
        if(file)
            std::fclose(file);
    }
};

template<std::size_t Size>
bool HasTerminator(const char (&value)[Size])
{
    return std::memchr(value, '\0', Size) != nullptr;
}

bool IsValidGroup(const _MODELGROUP& group)
{
    // INX reserves four 16-byte slots. Legacy writers also let the last
    // active name spill into unused slots (e.g. Monthorncrowler-H is 17
    // bytes). Keep the original bytes; selection bounds reads to this group
    // and requires an exact match against an actual SMD object name.
    return group.ModelNameCnt >= 0 && group.ModelNameCnt <= 4;
}

bool IsValid(const smMODELINFO& info)
{
    if(info.MotionCount > MOTION_INFO_MAX ||
       info.TalkMotionCount > TALK_MOTION_INFO_MAX)
        return false;

    if(!HasTerminator(info.szModelFile) ||
       !HasTerminator(info.szMotionFile) ||
       !HasTerminator(info.szSubModelFile) ||
       !HasTerminator(info.szLinkFile) ||
       !HasTerminator(info.szTalkLinkFile) ||
       !HasTerminator(info.szTalkMotionFile) ||
       !IsValidGroup(info.HighModel) ||
       !IsValidGroup(info.DefaultModel) ||
       !IsValidGroup(info.LowModel))
        return false;

    const auto validMotion = [](const smMOTIONINFO& motion)
    {
        return motion.ItemCodeCount >= -1 && motion.ItemCodeCount <= MOTION_TOOL_MAX;
    };
    return std::all_of(info.MotionInfo,
                       info.MotionInfo + info.MotionCount,
                       validMotion) &&
           std::all_of(info.TalkMotionInfo,
                       info.TalkMotionInfo + info.TalkMotionCount,
                       validMotion);
}

void CopyGroup(_MODELGROUP& destination, const LegacyModelGroup& source)
{
    destination.ModelNameCnt = source.ModelNameCnt;
    std::memcpy(destination.szModelName,
                source.szModelName,
                sizeof(destination.szModelName));
}

template<typename ItemCode, std::size_t MotionToolCount>
void CopyMotion(smMOTIONINFO& destination,
                const LegacyMotionInfo<ItemCode, MotionToolCount>& source)
{
    destination.State = source.State;
    destination.MotionKeyWord_1 = source.MotionKeyWord_1;
    destination.StartFrame = source.StartFrame;
    destination.MotionKeyWord_2 = source.MotionKeyWord_2;
    destination.EndFrame = source.EndFrame;
    std::copy(std::begin(source.EventFrame),
              std::end(source.EventFrame),
              std::begin(destination.EventFrame));
    destination.ItemCodeCount = source.ItemCodeCount;
    std::copy(std::begin(source.ItemCodeList),
              std::end(source.ItemCodeList),
              std::begin(destination.ItemCodeList));
    // Only the byte layout uses 255 for unarmed. In a word layout 255 is
    // an ordinary item index; normalize the byte sentinel while widening.
    if constexpr (sizeof(ItemCode) == 1)
        for (auto& item : destination.ItemCodeList)
            if (item == std::numeric_limits<ItemCode>::max())
                item = std::numeric_limits<std::uint16_t>::max();
    destination.dwJobCodeBit = source.dwJobCodeBit;
    std::copy(std::begin(source.SkillCodeList),
              std::end(source.SkillCodeList),
              std::begin(destination.SkillCodeList));
    destination.MapPosition = source.MapPosition;
    destination.Repeat = source.Repeat;
    destination.KeyCode = static_cast<CHAR>(source.KeyCode);
    destination.MotionFrame = source.MotionFrame;
}

template<typename ItemCode, std::size_t MotionToolCount>
void ConvertLegacy(const LegacyModelInfo<ItemCode, MotionToolCount>& source,
                   smMODELINFO& destination)
{
    std::memset(&destination, 0, sizeof(destination));
    std::memcpy(destination.szModelFile, source.szModelFile, sizeof(source.szModelFile));
    std::memcpy(destination.szMotionFile, source.szMotionFile, sizeof(source.szMotionFile));
    std::memcpy(destination.szSubModelFile, source.szSubModelFile, sizeof(source.szSubModelFile));
    CopyGroup(destination.HighModel, source.HighModel);
    CopyGroup(destination.DefaultModel, source.DefaultModel);
    CopyGroup(destination.LowModel, source.LowModel);
    for(std::size_t index = 0; index < MOTION_INFO_MAX; ++index)
        CopyMotion(destination.MotionInfo[index], source.MotionInfo[index]);
    destination.MotionCount = source.MotionCount;
    destination.FileTypeKeyWord = source.FileTypeKeyWord;
    destination.LinkFileKeyWord = source.LinkFileKeyWord;
    std::memcpy(destination.szLinkFile, source.szLinkFile, sizeof(source.szLinkFile));
    std::memcpy(destination.szTalkLinkFile, source.szTalkLinkFile, sizeof(source.szTalkLinkFile));
    std::memcpy(destination.szTalkMotionFile, source.szTalkMotionFile, sizeof(source.szTalkMotionFile));
    for(std::size_t index = 0; index < TALK_MOTION_INFO_MAX; ++index)
        CopyMotion(destination.TalkMotionInfo[index], source.TalkMotionInfo[index]);
    destination.TalkMotionCount = source.TalkMotionCount;
    std::copy(std::begin(source.NpcMotionRate),
              std::end(source.NpcMotionRate),
              std::begin(destination.NpcMotionRate));
    std::copy(std::begin(source.NpcMotionRateCnt),
              std::end(source.NpcMotionRateCnt),
              std::begin(destination.NpcMotionRateCnt));
    std::copy(std::begin(source.TalkMotionRate),
              std::end(source.TalkMotionRate),
              std::begin(destination.TalkMotionRate));
    std::copy(&source.TalkMotionRateCnt[0][0],
              &source.TalkMotionRateCnt[0][0] + TALK_MOTION_FILE_MAX * 100,
              &destination.TalkMotionRateCnt[0][0]);
}
}

bool IsSupportedFileSize(std::size_t fileSize)
{
    return fileSize == LegacyFileSize52 || fileSize == LegacyFileSize104;
}

bool IsTalkModelFile(const char* path, std::size_t fileSize)
{
    if(!IsSupportedFileSize(fileSize))
        return false;
    auto info = std::make_unique<smMODELINFO>();
    return Read(path, fileSize, *info) && info->szTalkMotionFile[0];
}

bool Read(const char* path, std::size_t fileSize, smMODELINFO& modelInfo)
{
    if(!path || !IsSupportedFileSize(fileSize))
        return false;

    std::unique_ptr<FILE, FileCloser> file(Platform::OpenFile(path, "rb"));
    if(!file)
        return false;

    if(fileSize == LegacyFileSize52)
    {
        LegacyModelInfo52 legacy{};
        if(std::fread(&legacy, sizeof(legacy), 1, file.get()) != 1)
            return false;
        ConvertLegacy(legacy, modelInfo);
    }
    else
    {
        LegacyModelInfo104 legacy{};
        if(std::fread(&legacy, sizeof(legacy), 1, file.get()) != 1)
            return false;
        ConvertLegacy(legacy, modelInfo);
    }

    return IsValid(modelInfo);
}
}
