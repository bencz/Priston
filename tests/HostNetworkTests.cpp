#include "client/network/ClientNetwork.h"
#include "server/network/ServerNetwork.h"
#include "shared/network/GameNetwork.h"
#include "shared/network/PacketCodec.h"
#include <array>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace
{
struct Counts { unsigned connected = 0, received = 0, disconnected = 0; } client, server;
const auto simulationThread = std::this_thread::get_id();
void Require(bool condition, const char* message) { if (!condition) throw std::runtime_error(message); }
int Connected(Counts& calls, smWINSOCK* connection)
{
    Require(std::this_thread::get_id() == simulationThread, "connection callback on worker thread");
    Require(connection->dwLastRecvTime == 1234, "host clock not used");
    connection->ExtData1 = &calls;
    ++calls.connected;
    return 1;
}
int Received(Counts& calls, Priston::Network::ReceivedPacket* packet)
{
    Require(std::this_thread::get_id() == simulationThread, "packet callback on worker thread");
    Require(packet->Connection()->ExtData1 == &calls, "packet routed to wrong host session");
    Require(packet->Size() == 8 && Priston::Network::Read32(
        reinterpret_cast<const std::uint8_t*>(packet->Data()) + 4) == 0x12345678, "host packet altered");
    ++calls.received;
    return 1;
}
int Disconnected(Counts& calls, smWINSOCK* connection)
{
    Require(std::this_thread::get_id() == simulationThread, "disconnect callback on worker thread");
    Require(!connection->online && connection->ExtData1 == &calls, "session lost before host cleanup");
    ++calls.disconnected;
    return 1;
}
void Exercise(Counts& calls)
{
    using namespace Priston;
    auto& game = Network::GetGameNetwork();
    game.Listen({"127.0.0.1", 0});
    auto transport = Platform::CreateNetwork();
    auto remote = transport->Connect(game.ListeningAt(), std::chrono::seconds(2));
    std::array<std::uint8_t, 8> bytes{};
    Network::Write32(bytes.data(), bytes.size());
    Network::Write32(bytes.data() + 4, 0x12345678);
    std::size_t sent = 0;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (!calls.received && std::chrono::steady_clock::now() < deadline)
    {
        if (sent < bytes.size())
        {
            const auto result = remote->Write(bytes.data() + sent, bytes.size() - sent);
            Require(result.status == Platform::IoStatus::Progress || result.status == Platform::IoStatus::WouldBlock,
                    "loopback send failed");
            sent += result.bytes;
        }
        game.Pump(std::chrono::milliseconds(10));
    }
    Require(calls.connected == 1 && calls.received == 1, "host did not receive connection and packet");
    Network::StopGameNetwork();
    Require(calls.disconnected == 1 && !Network::GameNetworkStarted(), "host shutdown did not clean up session");
}
}

// Test doubles at the original gameplay boundary. The production role bindings
// themselves are linked unchanged, without a client/server preprocessor define.
int ConnectPlayer(smWINSOCK* connection) { return Connected(client, connection); }
int DisconnectPlayer(smWINSOCK* connection) { return Disconnected(client, connection); }
int RecvPlayData(Priston::Network::ReceivedPacket* packet) { return Received(client, packet); }
int Serv_ConnectPlayer(smWINSOCK* connection) { return Connected(server, connection); }
int Serv_DisconnectPlayer(smWINSOCK* connection) { return Disconnected(server, connection); }
int RecvMessage(Priston::Network::ReceivedPacket* packet) { return Received(server, packet); }

int main()
{
    try
    {
        Priston::Client::StartClientNetwork([] { return 1234u; });
        Exercise(client);
        Require(!server.connected && !server.received && !server.disconnected, "client invoked server handlers");
        Priston::Server::StartServerNetwork(16, [] { return 1234u; });
        Exercise(server);
        Require(client.connected == 1 && client.received == 1 && client.disconnected == 1, "server invoked client handlers");
        std::cout << "Client/server network bindings, simulation thread and session lifetime passed\n";
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
