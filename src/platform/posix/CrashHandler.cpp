#include "platform/CrashHandler.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <csignal>
#include <cstring>
#include <execinfo.h>
#include <fcntl.h>
#include <unistd.h>

namespace
{
std::atomic_flag gInstalled = ATOMIC_FLAG_INIT;
std::array<char, 128> gReportPath = { 'P', 'r', 'i', 's', 't', 'o', 'n', '.', 'c', 'r', 'a', 's', 'h', '.', 'l', 'o', 'g', '\0' };

void WriteLiteral(int file, const char* text)
{
    const std::size_t length = std::strlen(text);
    std::size_t written = 0;
    while(written < length)
    {
        const ssize_t result = ::write(file, text + written, length - written);
        if(result <= 0)
            return;
        written += static_cast<std::size_t>(result);
    }
}

void WriteSignalNumber(int file, int signalNumber)
{
    char digits[16];
    char* end = digits + sizeof(digits);
    char* current = end;
    unsigned int value = signalNumber < 0
        ? static_cast<unsigned int>(-signalNumber)
        : static_cast<unsigned int>(signalNumber);
    do
    {
        *--current = static_cast<char>('0' + value % 10);
        value /= 10;
    }
    while(value != 0);
    if(signalNumber < 0)
        *--current = '-';
    ::write(file, current, static_cast<std::size_t>(end - current));
}

void CrashSignalHandler(int signalNumber, siginfo_t*, void*)
{
    const int file = ::open(gReportPath.data(), O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if(file >= 0)
    {
        WriteLiteral(file, "Priston process terminated by signal ");
        WriteSignalNumber(file, signalNumber);
        WriteLiteral(file, "\nNative stack trace:\n");

        void* frames[128];
        const int frameCount = ::backtrace(frames, static_cast<int>(std::size(frames)));
        if(frameCount > 0)
            ::backtrace_symbols_fd(frames, frameCount, file);
        ::fsync(file);
        ::close(file);
    }
    _exit(128 + signalNumber);
}
}

namespace Priston::Platform
{
void InstallCrashHandler(const char* applicationName)
{
    if(gInstalled.test_and_set())
        return;

    if(applicationName && *applicationName)
    {
        constexpr const char suffix[] = ".crash.log";
        const std::size_t nameLength = std::min(
            std::strlen(applicationName), gReportPath.size() - sizeof(suffix));
        std::memcpy(gReportPath.data(), applicationName, nameLength);
        std::memcpy(gReportPath.data() + nameLength, suffix, sizeof(suffix));
    }

    struct sigaction action {};
    action.sa_sigaction = CrashSignalHandler;
    action.sa_flags = SA_SIGINFO | SA_RESETHAND;
    sigemptyset(&action.sa_mask);
    for(const int signalNumber : { SIGSEGV, SIGABRT, SIGFPE, SIGILL, SIGBUS })
        sigaction(signalNumber, &action, nullptr);
}
}
