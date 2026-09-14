#include "shared/network/GameNetwork.h"
#include "shared/network/Ipv4Address.h"
#include "client/network/PacketInbox.h"
#include <iostream>
#include <stdexcept>
#include <thread>

using namespace Priston;
using namespace std::chrono_literals;
namespace
{
void Require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
std::vector<std::uint8_t> Command(std::uint32_t value = 42)
{
    std::vector<std::uint8_t> bytes(24);
    Network::Write32(bytes.data(), 24);
    Network::Write32(bytes.data() + 4, 0x48470080);
    Network::Write32(bytes.data() + 8, value);
    return bytes;
}
template<class Predicate> void Until(Network::GameNetwork& server, Predicate done)
{
    const auto deadline = std::chrono::steady_clock::now() + 2s;
    while (!done() && std::chrono::steady_clock::now() < deadline) server.Pump(5ms);
    Require(done(), "game callback timed out");
}
void Dispatch()
{
    std::vector<std::string> events;
    std::vector<Network::ReceivedPacket> retained;
    unsigned disconnected = 0;
    auto owner = std::this_thread::get_id();
    Network::GameNetwork* active = nullptr;
    Network::NetworkCallbacks callbacks;
    callbacks.now = [] { return 123456u; };
    callbacks.connected = [&](smWINSOCK& connection, Network::ConnectionOrigin origin)
    {
        Require(std::this_thread::get_id() == owner && origin == Network::ConnectionOrigin::Incoming, "accept dispatched in wrong context");
        Require(connection.PeerIpv4() == 0x0100007Fu && connection.dwDeadLockTime == 123456, "original IP/tick identity changed");
        connection.ExtData1 = &events;
        events.push_back("connected");
        return true;
    };
    callbacks.packet = [&](Network::ReceivedPacket& packet)
    {
        Require(std::this_thread::get_id() == owner && packet.Connection()->ExtData1 == &events, "packet lost session context");
        Require(packet.Size() == 24 && packet.WasEncoded(), "envelope or packet size lost during dispatch");
        Require(reinterpret_cast<std::uintptr_t>(packet.Data()) % alignof(std::uint64_t) == 0, "packet storage is misaligned");
        Require(Network::Read32(reinterpret_cast<const std::uint8_t*>(packet.Data()) + 8) == 42, "decoded payload changed");
        Require(packet.Connection()->dwLastRecvTime == 123456, "receive time uses another tick epoch");
        retained.push_back(packet);
        events.push_back("packet");
    };
    callbacks.disconnected = [&](smWINSOCK& connection)
    {
        Require(connection.ExtData1 == &events, "context cleared before session cleanup");
        ++disconnected;
        events.push_back("disconnected");
        active->Disconnect(&connection); // Cleanup must be idempotent under reentry.
    };
    Network::GameNetwork server(4, callbacks);
    active = &server;
    server.Listen({"127.0.0.1", 0});
    auto transport = Platform::CreateNetwork();
    smWINSOCK client(transport->Connect(server.ListeningAt(), 2s));
    const auto packet = Command();
    Require(client.Send2(reinterpret_cast<const char*>(packet.data()), packet.size()), "send failed");
    client.Stream()->ShutdownWrite();
    Until(server, [&] { return disconnected == 1; });
    Require(events == std::vector<std::string>{"connected", "packet", "disconnected"}, "final packet was lost or delivered after disconnect");
    Require(server.Connections().empty() && retained.size() == 1, "disconnected connection still registered");
    Require(!retained[0].Connection()->online && retained[0].Connection()->ExtData1 == nullptr, "retained event has dangling session state");
    // A reconnect must never reuse the identity of an event waiting in the UI queue.
    auto other = transport->Connect(server.ListeningAt(), 2s);
    Until(server, [&] { return !server.Connections().empty(); });
    Require(server.Connections()[0].get() != retained[0].Connection(), "reconnect reused a queued connection identity");
    server.Shutdown();
    Require(disconnected == 2, "shutdown missed or duplicated session cleanup");
}
void CallbackMutation()
{
    Network::GameNetwork* service = nullptr;
    unsigned received = 0, disconnected = 0;
    Network::NetworkCallbacks callbacks;
    callbacks.packet = [&](Network::ReceivedPacket& packet)
    {
        ++received;
        bool recursiveRejected = false;
        try { service->Pump(); } catch (const std::logic_error&) { recursiveRejected = true; }
        Require(recursiveRejected, "recursive network pump allowed");
        service->Disconnect(packet.Connection());
    };
    callbacks.disconnected = [&](smWINSOCK&) { ++disconnected; };
    Network::GameNetwork server(1, callbacks);
    service = &server;
    server.Listen({"127.0.0.1", 0});
    auto transport = Platform::CreateNetwork();
    smWINSOCK client(transport->Connect(server.ListeningAt(), 2s));
    const auto packet = Command();
    Require(client.Send2(reinterpret_cast<const char*>(packet.data()), packet.size()), "first send failed");
    Require(client.Send2(reinterpret_cast<const char*>(packet.data()), packet.size()), "second send failed");
    Until(server, [&] { return disconnected == 1; });
    Require(received == 1, "packet dispatched after callback detached its session");
    Require(!server.Connect("127.0.0.1", 65536), "port was truncated to 16 bits");
    bool wrongThreadRejected = false;
    std::thread wrong([&] { try { server.Pump(); } catch (const std::logic_error&) { wrongThreadRejected = true; } });
    wrong.join();
    Require(wrongThreadRejected, "game callbacks can run on an arbitrary worker thread");
    server.Shutdown();
}
void CapacityAndTruncation()
{
    unsigned disconnected = 0, received = 0;
    bool truncated = false;
    Network::NetworkCallbacks callbacks;
    callbacks.packet = [&](Network::ReceivedPacket&) { ++received; };
    callbacks.disconnected = [&](smWINSOCK& connection) { ++disconnected; truncated = connection.ProtocolError; };
    Network::GameNetwork server(1, callbacks);
    server.Listen({"127.0.0.1", 0});
    auto transport = Platform::CreateNetwork();
    auto first = transport->Connect(server.ListeningAt(), 2s);
    Until(server, [&] { return server.Connections().size() == 1; });
    auto extra = transport->Connect(server.ListeningAt(), 2s);
    server.Pump(10ms);
    Require(server.Connections().size() == 1 && disconnected == 0, "capacity rejection changed registered sessions");
    std::vector<Platform::PollRequest> ready{{extra.get(), Platform::Readable}};
    transport->Wait(ready, 2s);
    std::uint8_t byte = 0;
    Require(extra->Read(&byte, 1).status == Platform::IoStatus::Closed, "excess accepted socket leaked");
    const std::uint8_t incomplete[] = {24, 0, 0, 0, 0};
    const auto sent = first->Write(incomplete, sizeof(incomplete));
    Require(sent.bytes == sizeof(incomplete), "fragment send failed");
    first->ShutdownWrite();
    Until(server, [&] { return disconnected == 1; });
    Require(truncated && received == 0, "truncated packet was dispatched as a valid game command");
    server.Shutdown();
}
void AsyncAndInbox()
{
    auto transport = Platform::CreateNetwork();
    auto listener = transport->Listen({"127.0.0.1", 0});
    unsigned completed = 0, received = 0;
    auto owner = std::this_thread::get_id();
    Client::PacketInbox inbox;
    Network::NetworkCallbacks callbacks;
    callbacks.packet = [&](Network::ReceivedPacket& packet) { ++received; Require(inbox.Push(packet), "inbox rejected first event"); };
    Network::GameNetwork client(1, callbacks);
    smWINSOCK* outbound = nullptr;
    Require(client.ConnectAsync(listener->Local(), [&](smWINSOCK* connection)
    {
        Require(std::this_thread::get_id() == owner, "connect completion ran on DNS worker");
        Require(connection != nullptr, "asynchronous loopback connect failed");
        outbound = connection;
        ++completed;
    }), "async request rejected");
    Require(completed == 0, "completion escaped the game pump");
    Require(!client.ConnectAsync(listener->Local(), [](smWINSOCK*) {}), "pending attempt exceeded connection capacity");
    Until(client, [&] { return completed == 1; });
    auto accepted = listener->Accept();
    Require(accepted != nullptr, "async peer unavailable");
    smWINSOCK remote(std::move(accepted));
    const auto bytes = Command(99);
    Require(remote.Send2(reinterpret_cast<const char*>(bytes.data()), bytes.size()), "inbox send failed");
    Until(client, [&] { return received == 1; });
    auto original = inbox.Pop();
    Require(original && original->WasEncoded(), "queued event lost its envelope metadata");
    for (std::size_t i = 0; i < Client::PacketInbox::Capacity; ++i) Require(inbox.Push(*original), "original loading queue capacity shrank");
    Require(!inbox.Push(*original), "loading queue is unbounded");
    original->Data()[8] = 0;
    client.Disconnect(outbound);
    auto copy = inbox.Pop();
    Require(copy && !copy->Connection()->online && copy->Connection() == outbound, "queued connection identity was freed");
    Require(static_cast<unsigned char>(copy->Data()[8]) == 99, "queued packet aliases the caller's mutable buffer");
    inbox.Clear();
    Require(!inbox.Pop(), "inbox reset left queued messages");
    client.Shutdown();

    Network::GameNetwork stopping(1, callbacks);
    bool lateCompletion = false;
    Require(stopping.ConnectAsync(listener->Local(), [&](smWINSOCK*) { lateCompletion = true; }), "shutdown request rejected");
    stopping.Shutdown();
    Require(!lateCompletion && stopping.Connections().empty(), "connect completion touched game state after shutdown");

    unsigned failedCleanup = 0;
    callbacks.disconnected = [&](smWINSOCK&) { ++failedCleanup; };
    Network::GameNetwork failing(1, callbacks);
    bool completionEntered = false;
    Require(failing.ConnectAsync(listener->Local(), [&](smWINSOCK* connection)
    {
        Require(connection != nullptr, "failure fixture did not connect");
        completionEntered = true;
        throw std::runtime_error("game completion failed");
    }), "failure fixture request rejected");
    bool propagated = false;
    try { Until(failing, [&] { return completionEntered; }); }
    catch (const std::runtime_error& error) { propagated = std::string(error.what()) == "game completion failed"; }
    Require(propagated && failedCleanup == 1 && failing.Connections().empty(), "throwing completion leaked a game session");
    failing.Shutdown();
}
}
int main()
{
    try
    {
        Require(Network::ParseIpv4("127.0.0.1") == 0x0100007Fu && Network::FormatIpv4(0x0100007Fu) == "127.0.0.1", "IPv4 wire ordering changed");
        for (const auto* invalid : {"1.2.3", "1.2.3.256", "1.2.3.4x", "1..3.4", "-1.2.3.4", "::1"})
            Require(!Network::ParseIpv4(invalid), "invalid IPv4 accepted");
        Dispatch(); CallbackMutation(); CapacityAndTruncation(); AsyncAndInbox();
        std::cout << "Game callbacks, session lifetime, reconnect, capacity and EOF dispatch passed\n";
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    return 0;
}
