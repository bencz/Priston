#pragma once

#include "network/transport/smwsock.h"

#include <cstdint>
#include <cstring>
#include <vector>

// The transport tests' packets: size and code, then the sender's index, the packet's sequence and bytes that follow
// from both, so a receiver can tell a packet out of order or changed.
namespace TransportTestPackets
{
constexpr std::uint32_t kClientCode = 0x7e570001, kServerCode = 0x7e570002;

inline std::vector<char> Packet(std::uint32_t code, int sender, int sequence)
{
    const int payload = 8 + (sender * 131 + sequence * 977) % 1900;
    std::vector<char> bytes(8 + payload);
    const std::int32_t size = static_cast<std::int32_t>(bytes.size());
    std::memcpy(bytes.data(), &size, 4);
    std::memcpy(bytes.data() + 4, &code, 4);
    std::memcpy(bytes.data() + 8, &sender, 4);
    std::memcpy(bytes.data() + 12, &sequence, 4);
    for (std::size_t index = 16; index < bytes.size(); ++index)
        bytes[index] = static_cast<char>((sender * 7 + sequence * 13 + index * 31) & 0xff);
    return bytes;
}

inline bool Matches(const char *data, int length, std::uint32_t code, int sender, int sequence)
{
    const auto expected = Packet(code, sender, sequence);
    return length == static_cast<int>(expected.size()) && std::memcmp(data, expected.data(), expected.size()) == 0;
}

inline bool ReadExactly(SOCKET socket, char *data, int length)
{
    while (length > 0)
    {
        const int got = recv(socket, data, length, 0);
        if (got <= 0)
            return false;
        data += got;
        length -= got;
    }
    return true;
}
} // namespace TransportTestPackets
