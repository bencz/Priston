#pragma once

#include <cstddef>

struct smMODELINFO;

namespace Priston::ModelIndex
{
constexpr std::size_t LegacyFileSize52 = 67084;
constexpr std::size_t LegacyFileSize104 = 95268;

bool IsSupportedFileSize(std::size_t fileSize);
bool Read(const char* path, std::size_t fileSize, smMODELINFO& modelInfo);
}
