#pragma once

#include "platform/Types.h"
#include <cstdio>
#include <filesystem>
#include <string>

namespace Priston::Platform
{
bool PathExistsExact(const std::string& path);
bool EnsureDirectory(const std::string& path);
std::string ResolveCaseInsensitivePath(const std::string& path);
std::string NormalizeAssetPath(const char* path);
FILE* OpenFile(const char* path, const char* mode);
// Native asset paths retain Unicode on Windows. The char overload keeps the
// legacy byte-string contract used by game data and configuration.
std::filesystem::path NormalizeAssetPath(const std::filesystem::path& path);
FILE* OpenFile(const std::filesystem::path& path, const char* mode);
}

// Logical byte-string paths used by INX keys and camera files. These helpers
// preserve separator bytes; normalization belongs to the actual open boundary.
// ChangeFileExt owns thread-local scratch; SetDirectoryFromFile owns 128-byte
// metadata scratch and requires a path shorter than 128 bytes.
char *SetDirectoryFromFile(char *filename);
char *ChangeFileExt(char *filename, const char *extension);
char *smFindFile(char *filename, const char *extension = nullptr, DWORD *length = nullptr);
