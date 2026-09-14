#include "shared/network/ServerMap.h"
#include "shared/network/PacketCodec.h"
#include "shared/network/Heartbeat.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace
{
void Require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
}
int main()
{
    using namespace Priston::Network;
    try
    {
        // Original fileread.cpp writer emits 132 fixed bytes and 4 per address.
        // Leading padding deliberately makes the wire header unaligned.
        std::vector<std::uint8_t> storage(141, 0);
        auto* bytes = storage.data() + 1;
        Write32(bytes, 140);
        Write32(bytes + 4, 0x50324000);
        Write32(bytes + 128, 2);
        const std::uint8_t octets[] = {127,0,0,1,192,168,1,9};
        std::copy(std::begin(octets), std::end(octets), bytes + 132);
        ServerMap map;
        Require(DecodeServerMap(bytes, 140, map), "original compact map rejected");
        Require(map.count == 2 && map.addresses[0] == 0x0100007Fu && map.addresses[1] == 0x0901A8C0u && !map.addresses[2],
                "IPv4 byte order or runtime zero fill changed");
        for (std::size_t size = 0; size < 140; ++size) Require(!DecodeServerMap(bytes, size, map), "truncated map accepted");
        Write32(bytes + 128, 0xFFFFFFFFu);
        Require(!DecodeServerMap(bytes, 140, map) && map.count == 2, "untrusted count accepted or altered previous map");
        Write32(bytes + 128, 3);
        Require(!DecodeServerMap(bytes, 140, map), "count/body mismatch accepted");
        Write32(bytes + 128, 2);
        Write32(bytes + 4, 0x50324001);
        Require(!DecodeServerMap(bytes, 140, map), "wrong opcode accepted");
        std::array<std::uint8_t, 24> heartbeat{};
        Write32(heartbeat.data(), heartbeat.size());
        Write32(heartbeat.data() + 20, 0xFEDCBA98u); // Opaque Win32 EParam is echoed, never dereferenced.
        for (std::uint32_t code = 0x4847008Fu; code <= 0x48470091u; ++code)
        {
            Write32(heartbeat.data() + 4, code);
            const auto reply = BuildHeartbeatReply(heartbeat.data(), heartbeat.size());
            Require(reply && Read32(reply->data()) == 52 && Read32(reply->data() + 4) == code &&
                    Read32(reply->data() + 20) == 0xFEDCBA98u, "Win32 heartbeat reply layout changed");
            Require(std::all_of(reply->begin() + 24, reply->end(), [](auto byte) { return byte == 0; }), "heartbeat leaks padding data");
            for (std::size_t length = 0; length < heartbeat.size(); ++length)
                Require(!BuildHeartbeatReply(heartbeat.data(), length), "short heartbeat accepted");
        }
        Write32(heartbeat.data() + 4, 0x48470092u);
        Require(!BuildHeartbeatReply(heartbeat.data(), heartbeat.size()), "non-heartbeat opcode accepted");
        std::cout << "Original area-server map widths, compact length, endian order and failure preservation passed\n";
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    return 0;
}
