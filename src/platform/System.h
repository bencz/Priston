#pragma once

#include <cstdint>
#include <string>

namespace Priston::Platform
{
struct LocalTime
{
    std::uint16_t year;
    std::uint16_t month;
    std::uint16_t dayOfWeek;
    std::uint16_t day;
    std::uint16_t hour;
    std::uint16_t minute;
    std::uint16_t second;
    std::uint16_t milliseconds;
};

LocalTime LocalTimeNow();
std::string HostName();
bool RemoveFile(const std::string& path);
bool CopyFile(const std::string& source, const std::string& destination, bool failIfExists);
}

