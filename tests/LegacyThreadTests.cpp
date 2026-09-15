#include "platform/win32_compat/windows.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>

using namespace std::chrono_literals;

namespace
{
void Require(bool condition, const char* message)
{
    if(!condition)
        throw std::runtime_error(message);
}

struct WakeFixture
{
    std::atomic<bool> ready{false};
    std::atomic<bool> enterSuspend{false};
    std::atomic<bool> returned{false};
};

DWORD WINAPI MarkStarted(void* argument)
{
    static_cast<std::atomic<bool>*>(argument)->store(true, std::memory_order_release);
    return 0;
}

DWORD WINAPI SuspendAfterPublishedSleep(void* argument)
{
    auto& fixture = *static_cast<WakeFixture*>(argument);
    fixture.ready.store(true, std::memory_order_release);
    while(!fixture.enterSuspend.load(std::memory_order_acquire))
        std::this_thread::yield();
    SuspendThread(GetCurrentThread());
    fixture.returned.store(true, std::memory_order_release);
    return 0;
}

void EarlyResumeIsNotLost()
{
    WakeFixture fixture;
    HANDLE worker = CreateThread(nullptr, 0, SuspendAfterPublishedSleep, &fixture, 0, nullptr);
    Require(worker != nullptr, "legacy worker was not created");

    const auto readyDeadline = std::chrono::steady_clock::now() + 1s;
    while(!fixture.ready.load(std::memory_order_acquire) &&
          std::chrono::steady_clock::now() < readyDeadline)
        std::this_thread::yield();
    Require(fixture.ready.load(std::memory_order_acquire), "legacy worker did not publish sleep state");

    // smwsock publishes its sleep flag just before self-suspending. Preserve
    // a producer wake that lands in that small interval.
    Require(ResumeThread(worker) == 0, "running worker returned an invalid suspend count");
    fixture.enterSuspend.store(true, std::memory_order_release);

    const DWORD result = WaitForSingleObject(worker, 500);
    if(result == WAIT_TIMEOUT)
    {
        ResumeThread(worker);
        WaitForSingleObject(worker, 500);
    }
    Require(result == WAIT_OBJECT_0 && fixture.returned.load(std::memory_order_acquire),
            "resume was lost before the worker suspended");
    Require(CloseHandle(worker), "legacy worker handle did not close");
}

void CreateSuspendedStillWaitsForResume()
{
    std::atomic<bool> started{false};
    HANDLE worker = CreateThread(nullptr, 0, MarkStarted, &started, CREATE_SUSPENDED, nullptr);
    Require(worker != nullptr, "suspended worker was not created");

    std::this_thread::sleep_for(20ms);
    Require(!started.load(std::memory_order_acquire), "suspended worker ran before resume");
    Require(ResumeThread(worker) == 1, "suspended worker returned the wrong suspend count");
    Require(WaitForSingleObject(worker, 500) == WAIT_OBJECT_0, "resumed worker did not finish");
    Require(started.load(std::memory_order_acquire), "resumed worker never ran");
    Require(CloseHandle(worker), "suspended worker handle did not close");
}
}

int main()
{
    try
    {
        CreateSuspendedStillWaitsForResume();
        EarlyResumeIsNotLost();
        std::cout << "Legacy worker wakeups preserve early resume notifications\n";
        return 0;
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
