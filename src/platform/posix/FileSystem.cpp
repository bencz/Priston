#include "platform/FileSystem.h"

#include <cctype>
#include <filesystem>

namespace Priston::Platform
{
bool PathExistsExact(const std::string& path)
{
    std::error_code error;
    return !path.empty() && std::filesystem::exists(path, error);
}

bool EnsureDirectory(const std::string& path)
{
    if(path.empty())
        return false;
    std::error_code error;
    return std::filesystem::create_directory(path, error) ||
           std::filesystem::is_directory(path, error);
}

std::string ResolveCaseInsensitivePath(const std::string& path)
{
    if(path.empty() || PathExistsExact(path))
        return path;

    const std::filesystem::path requested(path);
    std::filesystem::path resolved = requested.is_absolute()
        ? requested.root_path() : std::filesystem::path();
    for(const auto& component : requested.relative_path())
    {
        if(component == ".")
            continue;
        if(component == "..")
        {
            resolved /= component;
            continue;
        }

        const std::filesystem::path directory = resolved.empty() ? "." : resolved;
        std::error_code error;
        std::filesystem::path matched = component;
        for(std::filesystem::directory_iterator entry(directory, error), end;
            !error && entry != end; entry.increment(error))
        {
            const std::string actual = entry->path().filename().string();
            const std::string wanted = component.string();
            if(actual.size() != wanted.size())
                continue;
            bool equal = true;
            for(std::size_t index = 0; index < actual.size(); ++index)
            {
                if(std::tolower(static_cast<unsigned char>(actual[index])) !=
                   std::tolower(static_cast<unsigned char>(wanted[index])))
                {
                    equal = false;
                    break;
                }
            }
            if(equal)
            {
                matched = entry->path().filename();
                break;
            }
        }
        resolved /= matched;
    }
    return resolved.empty() ? path : resolved.string();
}
}

