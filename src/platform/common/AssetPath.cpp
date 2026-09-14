#include "platform/FileSystem.h"

namespace Priston::Platform
{
std::string NormalizeAssetPath(const char* path)
{
    std::string normalized = path ? path : "";
    for(char& character : normalized)
    {
        if(character == '\\')
        {
            character = '/';
        }
    }
    return ResolveCaseInsensitivePath(normalized);
}

FILE* OpenFile(const char* path, const char* mode)
{
    if(!path || !mode)
    {
        return nullptr;
    }
    const std::string normalized = NormalizeAssetPath(path);
    return std::fopen(normalized.c_str(), mode);
}
}
