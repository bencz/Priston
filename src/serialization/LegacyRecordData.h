#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

struct TRANS_RECORD_DATA;

namespace Priston::LegacyRecordData
{
constexpr std::size_t CharacterInfoSize = 464;
constexpr std::size_t HeaderSize = 1776;
constexpr std::size_t Capacity = 111376;

bool Encode(const TRANS_RECORD_DATA& source,
            std::vector<std::uint8_t>& destination);
bool Decode(const void* source,
            std::size_t sourceSize,
            TRANS_RECORD_DATA& destination);
bool Load(const char* path, TRANS_RECORD_DATA& destination);
bool Save(const char* path,
          const TRANS_RECORD_DATA& source,
          std::size_t minimumFileSize = 0);
}
