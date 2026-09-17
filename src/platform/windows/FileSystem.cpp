#include "platform/FileSystem.h"

#include <direct.h>
#include <sys/stat.h>
#include <windows.h>

namespace Priston::Platform
{
bool PathExistsExact(const std::string& path)
{
    return !path.empty() && GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool EnsureDirectory(const std::string& path)
{
    if(path.empty())
        return false;
    if(_mkdir(path.c_str()) == 0)
        return true;
    struct _stat info {};
    return _stat(path.c_str(), &info) == 0 && (info.st_mode & _S_IFDIR) != 0;
}

std::string ResolveCaseInsensitivePath(const std::string& path)
{
    return path;
}
}
