#include "platform/network/Network.h"
#include "shared/network/PacketCodec.h"
#include "shared/smwsock.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <iostream>
#include <stdexcept>

using namespace Priston;
using namespace std::chrono_literals;
namespace
{
void Require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
std::vector<std::uint8_t> Command()
{
    std::vector<std::uint8_t> bytes(24);
    const std::uint32_t fields[] = {24, 0x48470080, 0x12345678, 0x90ABCDEF, 0, 0xFFFFFFFF};
    for (unsigned i = 0; i < 6; ++i) Network::Write32(bytes.data() + i * 4, fields[i]);
    return bytes;
}
void Codec()
{
    const auto packet = Command();
    // Golden output of the original EncodePacket2: key BEEF, sequence 1234,
    // English _PACKET_PASS_XOR ED. No native pointer or long participates.
    const std::vector<std::uint8_t> golden = {
        0x20,0,0,0,0x16,0x09,0x01,0x80,0x34,0x12,0xEF,0xBE,0x98,0x36,0xD1,0x2B,
        0xCA,0xE5,0x84,0x91,0xB2,0xFB,0x0A,0x6E,0x01,0xEE,0x89,0x48,0x8D,0,0x63,0x12};
    std::vector<std::uint8_t> encoded, decoded;
    Require(Network::EncodePacket(packet.data(), packet.size(), 0xBEEF, 0x1234, 0xED, encoded), "encode failed");
    Require(encoded == golden, "cipher differs from original protocol");
    std::uint32_t sequence = 0;
    Require(Network::DecodePacket(encoded.data(), encoded.size(), 0xED, decoded, sequence), "decode failed");
    Require(decoded == packet && sequence == 0x1234, "decoded packet differs");
    auto unaligned = std::vector<std::uint8_t>(3, 0);
    unaligned.insert(unaligned.end(), golden.begin(), golden.end());
    Require(Network::DecodePacket(unaligned.data() + 3, golden.size(), 0xED, decoded, sequence), "unaligned input rejected");
    for (std::size_t size = 0; size < golden.size(); ++size)
        Require(!Network::DecodePacket(golden.data(), size, 0xED, decoded, sequence), "truncated packet accepted");
    encoded.back() ^= 1;
    Require(!Network::DecodePacket(encoded.data(), encoded.size(), 0xED, decoded, sequence) && decoded == packet,
            "corrupt ciphertext accepted or overwrote result");
    Require(Network::EncodePacket(packet.data(), packet.size(), 0, 0, 0xED, encoded), "zero sequence encode failed");
    Require(Network::DecodePacket(encoded.data(), encoded.size(), 0xED, decoded, sequence) && sequence == 0,
            "zero sequence confused with decode failure");
    std::array<std::uint8_t, 8> invalid{255,255,255,255};
    Require(!Network::ValidPacket(invalid.data(), invalid.size()), "untrusted huge packet length accepted");
}
void Framing()
{
    const auto packet = Command();
    for (std::size_t split = 0; split <= packet.size(); ++split)
    {
        Network::PacketFramer framer;
        unsigned count = 0;
        const auto receive = [&](const std::uint8_t* bytes, std::size_t size)
        {
            Require(size == packet.size() && std::equal(bytes, bytes + size, packet.begin()), "split changed packet");
            ++count;
            return true;
        };
        Require(framer.Feed(packet.data(), split, receive), "first fragment rejected");
        Require(framer.Feed(packet.data() + split, packet.size() - split, receive), "second fragment rejected");
        Require(count == 1 && !framer.Incomplete(), "split packet emission count wrong");
    }
    Network::PacketFramer framer;
    unsigned count = 0;
    auto receive = [&](const std::uint8_t*, std::size_t) { ++count; return true; };
    auto coalesced = packet;
    coalesced.insert(coalesced.end(), packet.begin(), packet.end());
    Require(framer.Feed(coalesced.data(), coalesced.size(), receive) && count == 2, "coalesced packets lost");
    const std::uint8_t invalid[4] = {3,0,0,0};
    Require(!framer.Feed(invalid, 4, receive), "undersized frame accepted");
    Require(!framer.Feed(packet.data(), packet.size(), receive), "failed stream reused without reset");
    framer.Reset();
    Require(framer.Feed(packet.data(), packet.size(), receive), "framer reset failed");
}
class PartialStream final : public Platform::TcpStream
{
public:
    std::vector<std::uint8_t> written;
    std::size_t budget = 0;
    Platform::IoResult Read(std::uint8_t*, std::size_t) override { return {0, Platform::IoStatus::WouldBlock, 0}; }
    Platform::IoResult Write(const std::uint8_t* data, std::size_t size) override
    {
        if (!budget) return {0, Platform::IoStatus::WouldBlock, 0};
        const auto bytes = std::min({size, budget, std::size_t(3)});
        written.insert(written.end(), data, data + bytes);
        budget -= bytes;
        return {bytes, Platform::IoStatus::Progress, 0};
    }
    Platform::Endpoint Peer() const override { return {"127.0.0.1", 10009}; }
    Platform::Endpoint Local() const override { return {"127.0.0.1", 10010}; }
    void ShutdownWrite() override {}
};
void Queueing()
{
    auto stream = std::make_unique<PartialStream>();
    auto* observed = stream.get();
    smWINSOCK connection(std::move(stream));
    const auto packet = Command();
    observed->budget = 5;
    Require(connection.Send(reinterpret_cast<const char*>(packet.data()), packet.size()), "partial send rejected");
    Require(connection.PendingBytes() == packet.size() - 5, "partial write discarded bytes");
    Require(connection.Send(reinterpret_cast<const char*>(packet.data()), packet.size()), "queued send rejected");
    observed->budget = 100;
    Require(connection.Flush() && !connection.WantsWrite(), "queued writes did not drain");
    auto expected = packet;
    expected.insert(expected.end(), packet.begin(), packet.end());
    Require(observed->written == expected, "partial writes interleaved or duplicated packets");
    observed->budget = 0;
    std::vector<std::uint8_t> maximum(Network::MaxPacketSize);
    Network::Write32(maximum.data(), maximum.size());
    for (unsigned i = 0; i < smWINSOCK::MaxPendingBytes / maximum.size(); ++i)
        Require(connection.Send(reinterpret_cast<const char*>(maximum.data()), maximum.size()), "queue capacity too small");
    Require(!connection.Send(reinterpret_cast<const char*>(packet.data()), packet.size()), "unbounded queue growth allowed");
}
void Loopback()
{
    auto network = Platform::CreateNetwork();
    auto listener = network->Listen({"127.0.0.1", 0});
    Require(listener->Local().port != 0 && !listener->Accept(), "listener did not bind an ephemeral port");
    auto client = network->Connect(listener->Local(), 2s);
    std::vector<Platform::PollRequest> requests{{listener.get(), Platform::Readable}};
    network->Wait(requests, 2s);
    Require(requests[0].ready & Platform::Readable, "accept readiness missing");
    auto server = listener->Accept();
    Require(server && client->Peer().port == listener->Local().port && server->Peer().port == client->Local().port,
            "TCP endpoint identity mismatch");
    std::uint8_t probe{};
    Require(server->Read(&probe, 1).status == Platform::IoStatus::WouldBlock, "empty socket blocked or reported EOF");
    smWINSOCK sender(std::move(client)), receiver(std::move(server));
    const auto packet = Command();
    Require(sender.Send2(reinterpret_cast<const char*>(packet.data()), packet.size()), "encrypted TCP send failed");
    std::vector<std::vector<std::uint8_t>> packets;
    requests = {{receiver.Stream(), Platform::Readable}};
    network->Wait(requests, 2s);
    Require(receiver.ReadPackets(packets) && packets.size() == 1 && packets[0] == packet,
            "original packet failed TCP round trip");
    sender.dwEncPacketCode = 0x90010000u;
    sender.bEncXor = receiver.bDecXor = 0x37;
    Require(sender.Send2(reinterpret_cast<const char*>(packet.data()), packet.size()), "negotiated send failed");
    Require(sender.Send3(reinterpret_cast<const char*>(packet.data()), packet.size()), "default envelope send failed");
    const auto deadline = std::chrono::steady_clock::now() + 2s;
    while (packets.size() < 3 && std::chrono::steady_clock::now() < deadline)
    {
        network->Wait(requests, 10ms);
        Require(receiver.ReadPackets(packets), "negotiated/default envelope decode failed");
    }
    Require(packets.size() == 3 && packets[1] == packet && packets[2] == packet,
            "Send3 inherited negotiated Send2 code or XOR");
    // Send a repeated encrypted sequence: replay tracking belongs to the common
    // protocol layer and must behave identically through either platform backend.
    sender.EncPacketSendCount = 0x10;
    Require(sender.Send2(reinterpret_cast<const char*>(packet.data()), packet.size()), "repeat send failed");
    network->Wait(requests, 2s);
    Require(!receiver.ReadPackets(packets) && receiver.ProtocolError && !receiver.online, "replayed packet accepted");
    auto other = network->Connect(listener->Local(), 2s);
    requests = {{listener.get(), Platform::Readable}};
    network->Wait(requests, 2s);
    auto accepted = listener->Accept();
    Require(accepted != nullptr, "second accept failed");
    // A Windows stream must keep WSA alive even when the factory is destroyed.
    network.reset();
    other->ShutdownWrite();
    network = Platform::CreateNetwork();
    requests = {{accepted.get(), Platform::Readable}};
    network->Wait(requests, 2s);
    Require(accepted->Read(&probe, 1).status == Platform::IoStatus::Closed, "half-close did not report EOF");
    requests = {{other.get(), Platform::Readable}};
    network->Wait(requests, 1ms);
    Require(requests[0].ready == 0, "readiness retained stale bits");
}
}
int main()
{
    try
    {
        Codec(); Framing(); Queueing(); Loopback();
        std::cout << "Original packet vectors, fragmentation, bounded queues and platform TCP passed\n";
        return 0;
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
