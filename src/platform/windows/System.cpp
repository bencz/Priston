#include "platform/FileSystem.h"
#include "platform/System.h"

#include <chrono>
#include <filesystem>
#include <windows.h>

namespace Priston::Platform
{
LocalTime LocalTimeNow()
{
    SYSTEMTIME time {};
    GetLocalTime(&time);
    return {time.wYear, time.wMonth, time.wDayOfWeek, time.wDay,
        time.wHour, time.wMinute, time.wSecond, time.wMilliseconds};
}

std::string HostName()
{
    char name[MAX_COMPUTERNAME_LENGTH + 1] {};
    DWORD size = sizeof(name);
    return GetComputerNameA(name, &size) ? std::string(name, size) : std::string();
}

bool RemoveFile(const std::string& path)
{
    return DeleteFileA(path.c_str()) != FALSE;
}

bool CopyFile(const std::string& source, const std::string& destination, bool failIfExists)
{
    return CopyFileA(source.c_str(), destination.c_str(), failIfExists ? TRUE : FALSE) != FALSE;
}
}

