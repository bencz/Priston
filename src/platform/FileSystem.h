#pragma once

#include <cstdio>
#include <string>

namespace Priston::Platform
{
bool PathExistsExact(const std::string& path);
bool EnsureDirectory(const std::string& path);
std::string ResolveCaseInsensitivePath(const std::string& path);
std::string NormalizeAssetPath(const char* path);
FILE* OpenFile(const char* path, const char* mode);
}

