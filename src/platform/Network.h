#pragma once

#include <chrono>
#include <cstdint>

namespace Priston::Platform
{
using SocketHandle = std::intptr_t;

inline constexpr SocketHandle InvalidSocket = static_cast<SocketHandle>(-1);

enum NetworkEvent : std::uint32_t
{
    NetworkReadable = 1u << 0u,
    NetworkWritable = 1u << 1u,
    NetworkAcceptable = 1u << 2u,
    NetworkClosed = 1u << 3u,
    NetworkFailed = 1u << 4u
};

struct NetworkWaitResult
{
    std::uint32_t events = 0;
    int error = 0;
};

// The game transport keeps ownership of its socket and packet state. These
// functions contain only the operating-system boundary used by that transport.
bool InitializeNetwork();
void ShutdownNetwork();
int LastNetworkError();
bool SetSocketNonBlocking(SocketHandle socket, bool enabled);
bool SocketBytesAvailable(SocketHandle socket, std::uint32_t& bytes);
bool CloseSocket(SocketHandle socket);
NetworkWaitResult WaitForSocket(SocketHandle socket, std::uint32_t interest,
                                std::chrono::milliseconds timeout);
}
