#include "platform/CrashHandler.h"

#include <array>
#include <cstring>
#include <windows.h>
#include <dbghelp.h>

namespace
{
std::array<char, MAX_PATH> gDumpPath {};

LONG WINAPI WriteCrashDump(EXCEPTION_POINTERS* exception)
{
    HANDLE file = CreateFileA(gDumpPath.data(), GENERIC_WRITE, FILE_SHARE_READ,
        nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if(file == INVALID_HANDLE_VALUE)
        return EXCEPTION_CONTINUE_SEARCH;

    MINIDUMP_EXCEPTION_INFORMATION information {};
    information.ThreadId = GetCurrentThreadId();
    information.ExceptionPointers = exception;
    information.ClientPointers = FALSE;
    const BOOL written = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(),
        file, MiniDumpNormal, &information, nullptr, nullptr);
    CloseHandle(file);
    return written ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}
}

namespace Priston::Platform
{
void InstallCrashHandler(const char* applicationName)
{
    static bool installed = false;
    if(installed)
        return;
    installed = true;

    char executable[MAX_PATH] {};
    const DWORD length = GetModuleFileNameA(nullptr, executable, MAX_PATH);
    const char* baseName = applicationName && *applicationName ? applicationName : "Priston";
    if(length > 0 && length < MAX_PATH)
    {
        char* separator = std::strrchr(executable, '\\');
        const std::size_t directoryLength = separator
            ? static_cast<std::size_t>(separator - executable + 1) : 0;
        const std::size_t available = gDumpPath.size() - directoryLength;
        std::memcpy(gDumpPath.data(), executable, directoryLength);
        _snprintf_s(gDumpPath.data() + directoryLength, available, _TRUNCATE,
            "%s.dmp", baseName);
    }
    else
    {
        _snprintf_s(gDumpPath.data(), gDumpPath.size(), _TRUNCATE, "%s.dmp", baseName);
    }
    SetUnhandledExceptionFilter(WriteCrashDump);
}
}
