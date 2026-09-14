#include "platform/Network.h"

#include <algorithm>
#include <climits>
#include <winsock2.h>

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
}
