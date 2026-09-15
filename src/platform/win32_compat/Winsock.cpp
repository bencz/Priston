#include "platform/win32_compat/windows.h"

#include "platform/Network.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unistd.h>

#undef accept
#undef closesocket
#undef gethostbyname
#undef getsockopt
#undef inet_ntoa
#undef recv
#undef send

namespace
{
struct AsyncSocket
{
    HWND window = nullptr;
    UINT message = 0;
    long requested = 0;
    std::uint32_t reported = 0;
    std::uint64_t revision = 0;
};

std::uint32_t PlatformInterest(long requested)
{
    std::uint32_t interest = 0;
    if((requested & FD_READ) != 0)
        interest |= Priston::Platform::NetworkReadable;
    if((requested & FD_WRITE) != 0)
        interest |= Priston::Platform::NetworkWritable;
    if((requested & FD_ACCEPT) != 0)
        interest |= Priston::Platform::NetworkAcceptable;
    if((requested & FD_CLOSE) != 0)
        interest |= Priston::Platform::NetworkClosed;
    return interest;
}

long WindowsEvent(std::uint32_t event, long requested)
{
    if((event & Priston::Platform::NetworkAcceptable) != 0 && (requested & FD_ACCEPT) != 0)
        return FD_ACCEPT;
    if((event & Priston::Platform::NetworkReadable) != 0 && (requested & FD_READ) != 0)
        return FD_READ;
    if((event & Priston::Platform::NetworkWritable) != 0 && (requested & FD_WRITE) != 0)
        return FD_WRITE;
    if((event & (Priston::Platform::NetworkClosed | Priston::Platform::NetworkFailed)) != 0 &&
       (requested & FD_CLOSE) != 0)
        return FD_CLOSE;
    return 0;
}

class AsyncSocketMonitor
{
public:
    AsyncSocketMonitor() : worker_(&AsyncSocketMonitor::Run, this)
    {
    }

    ~AsyncSocketMonitor()
    {
        stop_.store(true, std::memory_order_release);
        changed_.notify_all();
        worker_.join();
    }

    int Register(SOCKET socket, HWND window, UINT message, long events)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if(events == 0)
            sockets_.erase(socket);
        else
            sockets_[socket] = {window, message, events, 0, nextRevision_++};
        changed_.notify_all();
        return 0;
    }

    void Remove(SOCKET socket)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        sockets_.erase(socket);
        changed_.notify_all();
    }

    void Rearm(SOCKET socket, std::uint32_t event)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto found = sockets_.find(socket);
        if(found != sockets_.end())
        {
            found->second.reported &= ~event;
            // WaitForSocket runs outside this mutex. A revision prevents an
            // older poll result from restoring the readiness bit after recv()
            // has rearmed it on another thread.
            found->second.revision = nextRevision_++;
        }
        changed_.notify_all();
    }

private:
    void Run()
    {
        while(!stop_.load(std::memory_order_acquire))
        {
            std::unordered_map<SOCKET, AsyncSocket> snapshot;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                if(sockets_.empty())
                    changed_.wait_for(lock, std::chrono::milliseconds(25));
                snapshot = sockets_;
            }

            for(const auto& [socket, registration] : snapshot)
            {
                const auto ready = Priston::Platform::WaitForSocket(
                    socket, PlatformInterest(registration.requested), std::chrono::milliseconds(0));
                const std::uint32_t current = ready.events;
                std::uint32_t newlyReady = 0;
                HWND window = nullptr;
                UINT message = 0;
                long requested = 0;
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    const auto found = sockets_.find(socket);
                    if(found == sockets_.end() ||
                       found->second.revision != registration.revision)
                        continue;
                    newlyReady = current & ~found->second.reported;
                    found->second.reported = current;
                    window = found->second.window;
                    message = found->second.message;
                    requested = found->second.requested;
                }

                while(newlyReady != 0)
                {
                    const long event = WindowsEvent(newlyReady, requested);
                    if(event == 0)
                        break;
                    std::uint32_t platformEvent = 0;
                    if(event == FD_ACCEPT) platformEvent = Priston::Platform::NetworkAcceptable;
                    else if(event == FD_READ) platformEvent = Priston::Platform::NetworkReadable;
                    else if(event == FD_WRITE) platformEvent = Priston::Platform::NetworkWritable;
                    else platformEvent = Priston::Platform::NetworkClosed | Priston::Platform::NetworkFailed;
                    newlyReady &= ~platformEvent;
                    const LPARAM reply = MAKELPARAM(event, ready.error);
                    PostMessage(window, message, static_cast<WPARAM>(socket), reply);
                }
            }

            std::unique_lock<std::mutex> lock(mutex_);
            changed_.wait_for(lock, std::chrono::milliseconds(8));
        }
    }

    std::mutex mutex_;
    std::condition_variable changed_;
    std::unordered_map<SOCKET, AsyncSocket> sockets_;
    std::uint64_t nextRevision_ = 1;
    std::atomic<bool> stop_{false};
    std::thread worker_;
};

AsyncSocketMonitor& Monitor()
{
    static AsyncSocketMonitor monitor;
    return monitor;
}
}

int PristonWSAStartup(WORD version, WSADATA* data)
{
    if(!Priston::Platform::InitializeNetwork())
        return Priston::Platform::LastNetworkError();
    if(data)
    {
        data->wVersion = version;
        data->wHighVersion = version;
    }
    return 0;
}

int PristonWSACleanup()
{
    Priston::Platform::ShutdownNetwork();
    return 0;
}

int PristonWSAGetLastError()
{
    return Priston::Platform::LastNetworkError();
}

int PristonWSAAsyncSelect(SOCKET socket, HWND window, UINT message, long events)
{
    if(socket == INVALID_SOCKET || (events != 0 && (!window || message == 0)))
        return SOCKET_ERROR;
    if(events != 0 && !Priston::Platform::SetSocketNonBlocking(socket, true))
        return SOCKET_ERROR;
    return Monitor().Register(socket, window, message, events);
}

int PristonCloseSocket(SOCKET socket)
{
    Monitor().Remove(socket);
    return Priston::Platform::CloseSocket(socket) ? 0 : SOCKET_ERROR;
}

int PristonIoctlSocket(SOCKET socket, long command, DWORD* value)
{
    if(!value)
        return SOCKET_ERROR;
    if(command == FIONREAD)
    {
        std::uint32_t available = 0;
        if(!Priston::Platform::SocketBytesAvailable(socket, available))
            return SOCKET_ERROR;
        *value = available;
        return 0;
    }
    if(command == FIONBIO)
        return Priston::Platform::SetSocketNonBlocking(socket, *value != 0) ? 0 : SOCKET_ERROR;
    errno = EINVAL;
    return SOCKET_ERROR;
}

int PristonGetSockOpt(SOCKET socket, int level, int option, char* value, int* size)
{
    if(!size || *size < 0)
    {
        errno = EINVAL;
        return SOCKET_ERROR;
    }
    socklen_t nativeSize = static_cast<socklen_t>(*size);
    const int result = ::getsockopt(socket, level, option, value, &nativeSize);
    *size = static_cast<int>(nativeSize);
    return result;
}

SOCKET PristonAccept(SOCKET socket, struct sockaddr* address, int* size)
{
    socklen_t nativeSize = size && *size >= 0 ? static_cast<socklen_t>(*size) : 0;
    SOCKET accepted;
    do
    {
        accepted = ::accept(socket, address, size ? &nativeSize : nullptr);
    } while(accepted == INVALID_SOCKET && errno == EINTR);
    Monitor().Rearm(socket, Priston::Platform::NetworkAcceptable);
    if(size)
        *size = static_cast<int>(nativeSize);
    return accepted;
}

int PristonRecv(SOCKET socket, char* buffer, int length, int flags)
{
    if(length < 0)
    {
        errno = EINVAL;
        return SOCKET_ERROR;
    }
    int result;
    do
    {
        result = static_cast<int>(::recv(socket, buffer, static_cast<std::size_t>(length), flags));
    } while(result == SOCKET_ERROR && errno == EINTR);

    // WSAAsyncSelect rearms FD_READ after every recv call. Without this, a
    // continuously readable POSIX socket never produces the next edge and the
    // legacy receive worker remains asleep until its timeout recovery runs.
    Monitor().Rearm(socket, Priston::Platform::NetworkReadable);
    return result;
}

int PristonSend(SOCKET socket, const char* buffer, int length, int flags)
{
    if(length < 0)
    {
        errno = EINVAL;
        return SOCKET_ERROR;
    }
    int result;
    do
    {
        result = static_cast<int>(::send(socket, buffer, static_cast<std::size_t>(length), flags));
    } while(result == SOCKET_ERROR && errno == EINTR);

    // Windows emits FD_WRITE again only after send reports that it would block.
    if(result == SOCKET_ERROR && (errno == EAGAIN || errno == EWOULDBLOCK))
        Monitor().Rearm(socket, Priston::Platform::NetworkWritable);
    return result;
}

PHOSTENT PristonGetHostByName(const char* name)
{
    if(name && name[0] != '\0')
        return ::gethostbyname(name);
    char host[256]{};
    if(gethostname(host, sizeof(host) - 1) != 0)
        return nullptr;
    return ::gethostbyname(host);
}

char* PristonInetNtoa(IN_ADDR address)
{
    thread_local char text[INET_ADDRSTRLEN]{};
    in_addr native{};
    native.s_addr = address.s_addr;
    return inet_ntop(AF_INET, &native, text, sizeof(text)) ? text : nullptr;
}
