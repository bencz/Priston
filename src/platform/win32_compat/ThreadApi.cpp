#include "platform/win32_compat/windows.h"

#include "platform/win32_compat/Handle.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstdint>
#include <memory>
#include <mutex>
#include <pthread.h>
#include <semaphore.h>
#include <utility>

struct PristonWin32ThreadState
{
    pthread_t native{};
    std::mutex mutex;
    std::condition_variable completion;
    sem_t resumeGate{};
    // -1 is one pending wake, 0 is running and positive values are the
    // Win32-compatible suspend count. The pending wake closes the race in the
    // legacy worker pattern that publishes its sleeping state immediately
    // before calling SuspendThread on itself.
    std::atomic<std::int64_t> suspendState{0};
    std::atomic<bool> terminateRequested{false};
    DWORD identifier = 0;
    DWORD exitCode = STILL_ACTIVE;
    bool finished = false;
    bool joinable = true;

    PristonWin32ThreadState()
    {
        sem_init(&resumeGate, 0, 0);
    }

    ~PristonWin32ThreadState()
    {
        sem_destroy(&resumeGate);
    }
};

namespace
{
constexpr std::intptr_t CurrentThreadToken = -2;
constexpr int SuspendSignal = SIGUSR2;

std::atomic<DWORD> nextThreadIdentifier{1};
std::once_flag suspendHandlerOnce;
thread_local PristonWin32ThreadState* currentThreadState = nullptr;
thread_local DWORD externalThreadIdentifier = 0;

bool IsCurrentThreadToken(HANDLE handle)
{
    return reinterpret_cast<std::intptr_t>(handle) == CurrentThreadToken;
}

PristonWin32ThreadState* ThreadState(HANDLE handle)
{
    if(!handle || handle == INVALID_HANDLE_VALUE || IsCurrentThreadToken(handle) ||
       handle->kind != PristonWin32HandleKind::Thread || !handle->thread)
        return nullptr;
    return handle->thread.get();
}

void WaitWhileSuspended(PristonWin32ThreadState* state)
{
    while(state && state->suspendState.load(std::memory_order_acquire) > 0 &&
          !state->terminateRequested.load(std::memory_order_acquire))
    {
        int result;
        do
        {
            result = sem_wait(&state->resumeGate);
        } while(result != 0 && errno == EINTR);
        if(result != 0)
            break;
    }
}

void SuspendSignalHandler(int)
{
    WaitWhileSuspended(currentThreadState);
}

void InstallSuspendSignalHandler()
{
    std::call_once(suspendHandlerOnce, []
    {
        struct sigaction action{};
        action.sa_handler = SuspendSignalHandler;
        sigemptyset(&action.sa_mask);
        action.sa_flags = SA_RESTART;
        sigaction(SuspendSignal, &action, nullptr);
    });
}

struct ThreadInvocation
{
    std::shared_ptr<PristonWin32ThreadState> state;
    LPTHREAD_START_ROUTINE routine = nullptr;
    LPVOID parameter = nullptr;
};

void CompleteThread(void* argument)
{
    auto* state = static_cast<PristonWin32ThreadState*>(argument);
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->finished = true;
    }
    state->completion.notify_all();
    currentThreadState = nullptr;
}

void* ThreadEntry(void* argument)
{
    std::unique_ptr<ThreadInvocation> invocation(static_cast<ThreadInvocation*>(argument));
    const auto state = invocation->state;
    const auto routine = invocation->routine;
    void* const parameter = invocation->parameter;
    currentThreadState = state.get();

    pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, nullptr);
    pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, nullptr);

    pthread_cleanup_push(CompleteThread, state.get());
    WaitWhileSuspended(state.get());
    if(!state->terminateRequested.load(std::memory_order_acquire))
    {
        const DWORD result = routine(parameter);
        std::lock_guard<std::mutex> lock(state->mutex);
        state->exitCode = result;
    }
    pthread_cleanup_pop(1);
    return nullptr;
}

DWORD PreviousSuspendCount(PristonWin32ThreadState* state, int change)
{
    if(!state)
        return 0xffffffffu;
    if(change > 0)
    {
        std::int64_t stateValue = state->suspendState.load(std::memory_order_acquire);
        while(true)
        {
            if(stateValue < 0)
            {
                if(state->suspendState.compare_exchange_weak(stateValue, 0,
                    std::memory_order_acq_rel, std::memory_order_acquire))
                    return 0;
                continue;
            }
            if(state->suspendState.compare_exchange_weak(stateValue, stateValue + 1,
                std::memory_order_acq_rel, std::memory_order_acquire))
                return static_cast<DWORD>(stateValue);
        }
    }

    std::int64_t stateValue = state->suspendState.load(std::memory_order_acquire);
    while(true)
    {
        if(stateValue < 0)
            return 0;
        const std::int64_t resumed = stateValue > 0 ? stateValue - 1 : -1;
        if(state->suspendState.compare_exchange_weak(stateValue, resumed,
            std::memory_order_acq_rel, std::memory_order_acquire))
        {
            if(stateValue == 1)
                sem_post(&state->resumeGate);
            return static_cast<DWORD>(stateValue);
        }
    }
}

bool JoinFinishedThread(PristonWin32ThreadState& state)
{
    std::lock_guard<std::mutex> lock(state.mutex);
    if(!state.joinable)
        return true;
    if(!state.finished)
        return false;
    state.joinable = false;
    return pthread_join(state.native, nullptr) == 0;
}
}

HANDLE CreateThread(void*, std::size_t stackSize, LPTHREAD_START_ROUTINE startRoutine,
                    LPVOID parameter, DWORD creationFlags, DWORD* threadId)
{
    if(!startRoutine || (creationFlags & ~CREATE_SUSPENDED) != 0)
        return nullptr;

    InstallSuspendSignalHandler();
    auto state = std::make_shared<PristonWin32ThreadState>();
    state->identifier = nextThreadIdentifier.fetch_add(1, std::memory_order_relaxed);
    if((creationFlags & CREATE_SUSPENDED) != 0)
        state->suspendState.store(1, std::memory_order_release);

    auto invocation = std::make_unique<ThreadInvocation>();
    invocation->state = state;
    invocation->routine = startRoutine;
    invocation->parameter = parameter;

    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    if(stackSize != 0)
    {
        const std::size_t adjusted = std::max<std::size_t>(stackSize, PTHREAD_STACK_MIN);
        if(pthread_attr_setstacksize(&attributes, adjusted) != 0)
        {
            pthread_attr_destroy(&attributes);
            return nullptr;
        }
    }

    const int result = pthread_create(&state->native, &attributes, ThreadEntry, invocation.get());
    pthread_attr_destroy(&attributes);
    if(result != 0)
        return nullptr;
    invocation.release();

    auto* handle = new PristonWin32Handle;
    handle->kind = PristonWin32HandleKind::Thread;
    handle->thread = std::move(state);
    if(threadId)
        *threadId = handle->thread->identifier;
    return handle;
}

[[noreturn]] void ExitThread(DWORD exitCode)
{
    if(currentThreadState)
    {
        std::lock_guard<std::mutex> lock(currentThreadState->mutex);
        currentThreadState->exitCode = exitCode;
    }
    pthread_exit(nullptr);
}

HANDLE GetCurrentThread()
{
    return reinterpret_cast<HANDLE>(CurrentThreadToken);
}

DWORD GetCurrentThreadId()
{
    if(currentThreadState)
        return currentThreadState->identifier;
    if(externalThreadIdentifier == 0)
        externalThreadIdentifier = nextThreadIdentifier.fetch_add(1, std::memory_order_relaxed);
    return externalThreadIdentifier;
}

DWORD SuspendThread(HANDLE thread)
{
    PristonWin32ThreadState* state = IsCurrentThreadToken(thread) ? currentThreadState : ThreadState(thread);
    if(!state)
        return 0xffffffffu;
    const DWORD previous = PreviousSuspendCount(state, 1);
    if((IsCurrentThreadToken(thread) || pthread_equal(pthread_self(), state->native)) &&
       state->suspendState.load(std::memory_order_acquire) > 0)
        WaitWhileSuspended(state);
    else if(previous == 0 && state->suspendState.load(std::memory_order_acquire) > 0)
        pthread_kill(state->native, SuspendSignal);
    return previous;
}

DWORD ResumeThread(HANDLE thread)
{
    return PreviousSuspendCount(ThreadState(thread), -1);
}

BOOL TerminateThread(HANDLE thread, DWORD exitCode)
{
    PristonWin32ThreadState* state = ThreadState(thread);
    if(!state)
        return FALSE;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if(state->finished)
            return FALSE;
        state->exitCode = exitCode;
        state->terminateRequested.store(true, std::memory_order_release);
        state->suspendState.store(0, std::memory_order_release);
    }
    sem_post(&state->resumeGate);
    return pthread_cancel(state->native) == 0 ? TRUE : FALSE;
}

DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds)
{
    PristonWin32ThreadState* state = ThreadState(handle);
    if(!state)
        return WAIT_FAILED;
    std::unique_lock<std::mutex> lock(state->mutex);
    const bool finished = milliseconds == INFINITE
        ? (state->completion.wait(lock, [state] { return state->finished; }), true)
        : state->completion.wait_for(lock, std::chrono::milliseconds(milliseconds),
                                    [state] { return state->finished; });
    lock.unlock();
    if(!finished)
        return WAIT_TIMEOUT;
    return JoinFinishedThread(*state) ? WAIT_OBJECT_0 : WAIT_FAILED;
}

BOOL GetExitCodeThread(HANDLE thread, DWORD* exitCode)
{
    PristonWin32ThreadState* state = ThreadState(thread);
    if(!state || !exitCode)
        return FALSE;
    std::lock_guard<std::mutex> lock(state->mutex);
    *exitCode = state->finished ? state->exitCode : STILL_ACTIVE;
    return TRUE;
}

BOOL SetThreadPriority(HANDLE thread, int priority)
{
    PristonWin32ThreadState* state = IsCurrentThreadToken(thread) ? currentThreadState : ThreadState(thread);
    const pthread_t native = state ? state->native : pthread_self();
    int policy = 0;
    sched_param parameters{};
    if(pthread_getschedparam(native, &policy, &parameters) != 0)
        return FALSE;
    const int minimum = sched_get_priority_min(policy);
    const int maximum = sched_get_priority_max(policy);
    if(minimum < 0 || maximum < 0)
        return FALSE;
    if(priority >= THREAD_PRIORITY_HIGHEST)
        parameters.sched_priority = maximum;
    else if(priority >= THREAD_PRIORITY_ABOVE_NORMAL)
        parameters.sched_priority = minimum + (maximum - minimum) * 3 / 4;
    else
        parameters.sched_priority = minimum + (maximum - minimum) / 2;
    return pthread_setschedparam(native, policy, &parameters) == 0 ? TRUE : FALSE;
}

BOOL PristonCloseThreadHandle(HANDLE handle)
{
    PristonWin32ThreadState* state = ThreadState(handle);
    if(!state)
        return FALSE;
    bool success = true;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if(state->joinable)
        {
            if(state->finished)
            {
                state->joinable = false;
                success = pthread_join(state->native, nullptr) == 0;
            }
            else
            {
                state->joinable = false;
                success = pthread_detach(state->native) == 0;
            }
        }
    }
    delete handle;
    return success ? TRUE : FALSE;
}
