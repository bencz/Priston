#include "platform/Network.h"

#include <algorithm>
#include <climits>
#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>

namespace Priston::Platform
{
bool InitializeNetwork()
{
    WSADATA data{};
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
}

void ShutdownNetwork()
{
    WSACleanup();
}

int LastNetworkError()
{
    return WSAGetLastError();
}

bool SetSocketNonBlocking(SocketHandle socket, bool enabled)
{
    u_long mode = enabled ? 1u : 0u;
    return ioctlsocket(static_cast<SOCKET>(socket), FIONBIO, &mode) == 0;
}

bool SocketBytesAvailable(SocketHandle socket, std::uint32_t& bytes)
{
    u_long available = 0;
    if(ioctlsocket(static_cast<SOCKET>(socket), FIONREAD, &available) != 0)
        return false;
    bytes = static_cast<std::uint32_t>(available);
    return true;
}

bool CloseSocket(SocketHandle socket)
{
    return socket != InvalidSocket && closesocket(static_cast<SOCKET>(socket)) == 0;
}

NetworkWaitResult WaitForSocket(SocketHandle socket, std::uint32_t interest,
                                std::chrono::milliseconds timeout)
{
    WSAPOLLFD descriptor{};
    descriptor.fd = static_cast<SOCKET>(socket);
    if((interest & (NetworkReadable | NetworkAcceptable)) != 0)
        descriptor.events |= POLLRDNORM;
    if((interest & NetworkWritable) != 0)
        descriptor.events |= POLLWRNORM;

    NetworkWaitResult ready{};
    const auto bounded = std::clamp<std::int64_t>(timeout.count(), 0, INT_MAX);
    const int result = WSAPoll(&descriptor, 1, static_cast<int>(bounded));
    if(result == SOCKET_ERROR)
    {
        ready.events = NetworkFailed;
        ready.error = WSAGetLastError();
        return ready;
    }
    if(result == 0)
        return ready;
    if((descriptor.revents & (POLLRDNORM | POLLIN)) != 0)
        ready.events |= (interest & NetworkAcceptable) != 0 ? NetworkAcceptable : NetworkReadable;
    if((descriptor.revents & (POLLWRNORM | POLLOUT)) != 0)
        ready.events |= NetworkWritable;
    if((descriptor.revents & POLLHUP) != 0)
        ready.events |= NetworkClosed;
    if((descriptor.revents & (POLLERR | POLLNVAL)) != 0)
    {
        ready.events |= NetworkFailed;
        ready.error = WSAGetLastError();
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
