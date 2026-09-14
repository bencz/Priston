#include "platform/Directory.h"

#include "platform/FileSystem.h"

#include <filesystem>

namespace Priston::Platform
{
bool ListDirectoryNames(const std::string& path, std::vector<std::string>& names)
{
    names.clear();

    const std::string resolved = ResolveCaseInsensitivePath(path);
    std::error_code error;
    std::filesystem::directory_iterator entry(resolved, error);
    const std::filesystem::directory_iterator end;
    if(error)
    {
        return false;
    }

    while(entry != end)
    {
        names.push_back(entry->path().filename().string());
        entry.increment(error);
        if(error)
        {
            names.clear();
            return false;
        }
    }
    return true;
}
}
