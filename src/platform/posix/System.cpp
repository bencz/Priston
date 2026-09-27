#include "platform/FileSystem.h"
#include "platform/System.h"
#include "platform/Types.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <stdexcept>
#include <thread>
#include <unistd.h>

namespace Priston::Platform
{
LocalTime LocalTimeNow()
{
    const auto now = std::chrono::system_clock::now();
    const auto seconds = std::chrono::time_point_cast<std::chrono::seconds>(now);
    const std::time_t time = std::chrono::system_clock::to_time_t(seconds);
    std::tm calendar {};
    if(!localtime_r(&time, &calendar))
        throw std::runtime_error("Cannot read local calendar time");
    return {
        static_cast<std::uint16_t>(calendar.tm_year + 1900),
        static_cast<std::uint16_t>(calendar.tm_mon + 1),
        static_cast<std::uint16_t>(calendar.tm_wday),
        static_cast<std::uint16_t>(calendar.tm_mday),
        static_cast<std::uint16_t>(calendar.tm_hour),
        static_cast<std::uint16_t>(calendar.tm_min),
        static_cast<std::uint16_t>(calendar.tm_sec),
        static_cast<std::uint16_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now - seconds).count())};
}

std::string HostName()
{
    char name[256] {};
    if(gethostname(name, sizeof(name)) != 0 || name[sizeof(name) - 1] != 0)
        throw std::runtime_error("Cannot read host name");
    return name;
}

bool RemoveFile(const std::string& path)
{
    const std::string normalized = NormalizeAssetPath(path.c_str());
    return ::unlink(normalized.c_str()) == 0;
}

bool CopyFile(const std::string& source, const std::string& destination, bool failIfExists)
{
    const std::filesystem::copy_options options = failIfExists
        ? std::filesystem::copy_options::none
        : std::filesystem::copy_options::overwrite_existing;
    std::error_code error;
    return std::filesystem::copy_file(
        NormalizeAssetPath(source.c_str()), destination, options, error);
}

void SleepUntil(std::chrono::steady_clock::time_point deadline)
{
    std::this_thread::sleep_until(deadline);
}
}

BOOL CopyFile(const char* source, const char* destination, BOOL failIfExists)
{
    return source && destination &&
           Priston::Platform::CopyFile(source, destination, failIfExists != FALSE)
        ? TRUE : FALSE;
}
