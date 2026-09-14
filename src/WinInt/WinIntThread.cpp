#include "WinIntThread.h"

#include "WavIntHttp.h"
#include "platform/FileSystem.h"

#include <curl/curl.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <thread>

namespace
{
std::atomic<bool> errorState{false};
std::atomic<bool> workerActive{false};
std::mutex lifecycleMutex;
std::mutex workMutex;
std::condition_variable workAvailable;
std::thread worker;
bool exitRequested = false;
std::uint64_t pendingRequests = 0;
bool curlInitialized = false;

void WorkerMain()
{
    for(;;)
    {
        {
            std::unique_lock<std::mutex> lock(workMutex);
            workAvailable.wait(lock, [] {
                return exitRequested || pendingRequests != 0;
            });
            if(exitRequested)
                break;
            pendingRequests = 0;
            workerActive.store(true, std::memory_order_release);
        }

        MainWavIntHttp();
        workerActive.store(false, std::memory_order_release);
    }
    workerActive.store(false, std::memory_order_release);
}
}

int CreateWinIntThread()
{
    std::lock_guard<std::mutex> lifecycleLock(lifecycleMutex);
    if(errorState.load(std::memory_order_acquire))
        return FALSE;
    if(worker.joinable())
        return TRUE;

    if(curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
    {
        ErrorWinIntThread();
        return FALSE;
    }
    curlInitialized = true;

    if(!Priston::Platform::EnsureDirectory("SaveData") ||
       !Priston::Platform::EnsureDirectory("SaveData/TalkWav") ||
       CreateWavIntHttp("http://211.39.144.158/NPCSound/") == FALSE)
    {
        curl_global_cleanup();
        curlInitialized = false;
        ErrorWinIntThread();
        return FALSE;
    }

    {
        std::lock_guard<std::mutex> workLock(workMutex);
        exitRequested = false;
        pendingRequests = 0;
    }

    try
    {
        worker = std::thread(WorkerMain);
    }
    catch(...)
    {
        DestroyWavIntHttp();
        curl_global_cleanup();
        curlInitialized = false;
        ErrorWinIntThread();
        return FALSE;
    }
    return TRUE;
}

void DestroyWinIntThread()
{
    std::unique_lock<std::mutex> lifecycleLock(lifecycleMutex);
    if(worker.joinable())
    {
        {
            std::lock_guard<std::mutex> workLock(workMutex);
            exitRequested = true;
            pendingRequests = 0;
        }
        workAvailable.notify_all();
        std::thread finishingWorker = std::move(worker);
        lifecycleLock.unlock();
        finishingWorker.join();
        lifecycleLock.lock();
    }

    DestroyWavIntHttp();
    if(curlInitialized)
    {
        curl_global_cleanup();
        curlInitialized = false;
    }
}

void ErrorWinIntThread()
{
    errorState.store(true, std::memory_order_release);
}

int IsErrorWinIntThread()
{
    return errorState.load(std::memory_order_acquire) ? TRUE : FALSE;
}

int IsWinIntThreadState()
{
    return workerActive.load(std::memory_order_acquire) ? TRUE : FALSE;
}

int WinIntThreadResume()
{
    if(IsErrorWinIntThread())
        return FALSE;

    {
        std::lock_guard<std::mutex> lifecycleLock(lifecycleMutex);
        if(!worker.joinable())
            return FALSE;
    }
    {
        std::lock_guard<std::mutex> workLock(workMutex);
        if(exitRequested)
            return FALSE;
        ++pendingRequests;
    }
    workAvailable.notify_one();
    return TRUE;
}
