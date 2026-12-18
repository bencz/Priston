#include "platform/Network.h"

#include <algorithm>
#include <cerrno>
#include <climits>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <arpa/inet.h>
#include <cstring>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace Priston::Platform
{
bool InitializeNetwork()
{
    return true;
}

void ShutdownNetwork()
{
}

int LastNetworkError()
{
    return errno;
}

bool SetSocketNonBlocking(SocketHandle socket, bool enabled)
{
    const int descriptor = static_cast<int>(socket);
    const int flags = fcntl(descriptor, F_GETFL, 0);
    if(flags < 0)
        return false;
    const int changed = enabled ? flags | O_NONBLOCK : flags & ~O_NONBLOCK;
    return fcntl(descriptor, F_SETFL, changed) == 0;
}

bool SocketBytesAvailable(SocketHandle socket, std::uint32_t& bytes)
{
    int available = 0;
    if(ioctl(static_cast<int>(socket), FIONREAD, &available) != 0)
        return false;
    bytes = static_cast<std::uint32_t>(std::max(available, 0));
    return true;
}

bool CloseSocket(SocketHandle socket)
{
    if(socket == InvalidSocket)
        return false;
    int result;
    do
    {
        result = close(static_cast<int>(socket));
    } while(result != 0 && errno == EINTR);
    return result == 0;
}

NetworkWaitResult WaitForSocket(SocketHandle socket, std::uint32_t interest,
                                std::chrono::milliseconds timeout)
{
    pollfd descriptor{};
    descriptor.fd = static_cast<int>(socket);
    if((interest & (NetworkReadable | NetworkAcceptable)) != 0)
        descriptor.events |= POLLIN;
    if((interest & NetworkWritable) != 0)
        descriptor.events |= POLLOUT;

    int result;
    do
    {
        const auto bounded = std::clamp<std::int64_t>(timeout.count(), 0, INT_MAX);
        result = poll(&descriptor, 1, static_cast<int>(bounded));
    } while(result < 0 && errno == EINTR);

    NetworkWaitResult ready{};
    if(result < 0)
    {
        ready.events = NetworkFailed;
        ready.error = errno;
        return ready;
    }
    if(result == 0)
        return ready;
    if((descriptor.revents & POLLIN) != 0)
        ready.events |= (interest & NetworkAcceptable) != 0 ? NetworkAcceptable : NetworkReadable;
    if((descriptor.revents & POLLOUT) != 0)
        ready.events |= NetworkWritable;
    short closeEvents = POLLHUP;
#if defined(POLLRDHUP)
    closeEvents |= POLLRDHUP;
#endif
    if((descriptor.revents & closeEvents) != 0)
        ready.events |= NetworkClosed;
    if((descriptor.revents & (POLLERR | POLLNVAL)) != 0)
    {
        ready.events |= NetworkFailed;
        socklen_t size = sizeof(ready.error);
        if(getsockopt(descriptor.fd, SOL_SOCKET, SO_ERROR, &ready.error, &size) != 0)
            ready.error = errno;
    }
    return ready;
}

bool ParseIPv4(const char* text, std::uint32_t& address)
{
    in_addr parsed{};
    if(!text || inet_pton(AF_INET, text, &parsed) != 1)
        return false;
    std::memcpy(&address, &parsed, sizeof(address));
    return true;
}

bool FormatIPv4(std::uint32_t address, char* text, std::size_t size)
{
    in_addr value{};
    std::memcpy(&value, &address, sizeof(address));
    return text && size > 0 && inet_ntop(AF_INET, &value, text, size) != nullptr;
}

bool ResolveIPv4(const char* host, std::uint32_t& address)
{
    char name[256] = {};
    if(!host || !*host)
    {
        if(gethostname(name, sizeof(name) - 1) != 0)
            return false;
        host = name;
    }
    addrinfo hints{};
    hints.ai_family = AF_INET;
    addrinfo* found = nullptr;
    if(getaddrinfo(host, nullptr, &hints, &found) != 0 || !found)
        return false;
    const auto* ipv4 = reinterpret_cast<const sockaddr_in*>(found->ai_addr);
    std::memcpy(&address, &ipv4->sin_addr, sizeof(address));
    freeaddrinfo(found);
    return true;
}
}
