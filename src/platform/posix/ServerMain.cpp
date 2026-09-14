#include <windows.h>

#include "platform/ServerConsole.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <filesystem>
#include <iostream>
#include <system_error>
#include <thread>
#include <unistd.h>

extern INT WINAPI WinMain(HINSTANCE instance, HINSTANCE previousInstance,
    LPSTR commandLine, INT showCommand);

namespace
{
volatile std::sig_atomic_t shutdownRequested = 0;

void HandleShutdownSignal(int)
{
    shutdownRequested = 1;
}
}

int main()
{
    char executable[4096] {};
    const ssize_t length = readlink("/proc/self/exe", executable, sizeof(executable) - 1);
    if(length > 0)
    {
        executable[length] = 0;
        std::error_code error;
        std::filesystem::current_path(std::filesystem::path(executable).parent_path(), error);
        if(error)
        {
            std::cerr << "Unable to use the server runtime directory: "
                      << error.message() << '\n';
            return 1;
        }
    }
    std::signal(SIGINT, HandleShutdownSignal);
    std::signal(SIGTERM, HandleShutdownSignal);

    std::atomic_bool serverFinished{false};
    std::thread signalMonitor([&serverFinished]
    {
        while(!serverFinished.load(std::memory_order_acquire))
        {
            if(shutdownRequested)
            {
                Priston::Platform::ReportServerStopping();
                PostQuitMessage(0);
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    });

    const int result = WinMain(nullptr, nullptr, const_cast<char*>(""), 0);
    serverFinished.store(true, std::memory_order_release);
    signalMonitor.join();
    return result;
}
