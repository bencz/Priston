#pragma once

#include <chrono>
#include <cstddef>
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

// IPv4 addresses in network byte order, as sockaddr_in holds them. These replace inet_addr, inet_ntoa and
// gethostbyname, whose results live in buffers the socket library shares.
// Dotted decimal ("10.0.0.1") only.
bool ParseIPv4(const char* text, std::uint32_t& address);
// Writes the dotted text and its terminator; false when it does not fit (16 bytes always do).
bool FormatIPv4(std::uint32_t address, char* text, std::size_t size);
// The first IPv4 address of a host name; an empty name is this machine.
bool ResolveIPv4(const char* host, std::uint32_t& address);

template<std::size_t Size> bool FormatIPv4(std::uint32_t address, char (&text)[Size])
{
    static_assert(Size >= 16, "an IPv4 address needs 16 bytes");
    return FormatIPv4(address, text, Size);
}
// inet_addr's answer: the address, or all ones (INADDR_NONE) when the text is not one.
inline std::uint32_t IPv4AddressOrNone(const char* text)
{
    std::uint32_t address = 0;
    return ParseIPv4(text, address) ? address : 0xFFFFFFFFu;
}
}
