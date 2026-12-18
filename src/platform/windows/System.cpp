#include "platform/FileSystem.h"
#include "platform/System.h"
#include "platform/Window.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <windows.h>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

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
    return ::CopyFileA(source.c_str(), destination.c_str(), failIfExists ? TRUE : FALSE) != FALSE;
}

namespace
{
struct Timer
{
    HANDLE handle = CreateWaitableTimerExW(nullptr, nullptr,
        CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    ~Timer() { if(handle) CloseHandle(handle); }
};
}

void SleepUntil(std::chrono::steady_clock::time_point deadline)
{
    using Clock = std::chrono::steady_clock;
    thread_local const Timer timer;
    const auto remaining = std::chrono::duration_cast<std::chrono::nanoseconds>(deadline - Clock::now());
    if(remaining.count() <= 0)
        return;
    LARGE_INTEGER due{};
    due.QuadPart = -std::max<LONGLONG>(1, remaining.count() / 100);
    if(timer.handle && SetWaitableTimer(timer.handle, &due, 0, nullptr, nullptr, FALSE) &&
        WaitForSingleObject(timer.handle, INFINITE) == WAIT_OBJECT_0)
        return;
    while(Clock::now() < deadline)
        SwitchToThread();
}

void WaitMessageUntil(std::chrono::steady_clock::time_point deadline)
{
    using Clock = std::chrono::steady_clock;
    thread_local const Timer timer;
    const auto remaining = std::chrono::duration_cast<std::chrono::nanoseconds>(deadline - Clock::now());
    if(remaining.count() <= 0)
        return;
    LARGE_INTEGER due{};
    due.QuadPart = -std::max<LONGLONG>(1, remaining.count() / 100);
    if(timer.handle && SetWaitableTimer(timer.handle, &due, 0, nullptr, nullptr, FALSE))
    {
        MsgWaitForMultipleObjectsEx(1, &timer.handle, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        return;
    }
    const auto milliseconds = std::chrono::ceil<std::chrono::milliseconds>(remaining).count();
    MsgWaitForMultipleObjectsEx(0, nullptr, static_cast<DWORD>(milliseconds), QS_ALLINPUT, MWMO_INPUTAVAILABLE);
}
}

