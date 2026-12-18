#include "network/transport/smwsock.h"
#include "TransportTestPackets.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

int WSAMessage_Read(WPARAM wParam, LPARAM lParam);
int WSAMessage_Closed(WPARAM wParam, LPARAM lParam);
extern HWND hwnd;
extern CRITICAL_SECTION cSection;

namespace
{
using namespace TransportTestPackets;

void Require(bool ok, const std::string &message)
{
    if (!ok)
        throw std::runtime_error(message);
}

constexpr int kConnections = 8;
// A burst stays under the 256 KB a socket queues (200 packets are 189-196 KB): beyond it Send refuses by design.
constexpr int kGamePackets = 200;
constexpr int kPeerPackets = 400;

struct ClientState
{
    smWINSOCK *sockets[kConnections] = {};
    int replies[kConnections] = {};
    std::string error;
};
ClientState *client = nullptr;

// A reply from the peer: the next one for its connection, whole.
int Received(smTHREADSOCK *SockInfo)
{
    // The receive state as the threads used to leave it: an encrypted packet's handler bounds it by BuffCnt.
    int code = 0;
    std::memcpy(&code, SockInfo->Buff + 4, 4);
    if (SockInfo->BuffCnt != SockInfo->RecvLen || !SockInfo->Sucess || SockInfo->RecvCode != code)
    {
        client->error = "a packet was dispatched without its receive state";
        return FALSE;
    }
    int index = -1;
    for (int connection = 0; connection < kConnections; ++connection)
        if (client->sockets[connection] == SockInfo->smMySock)
            index = connection;
    if (index < 0 || !Matches(SockInfo->Buff, SockInfo->RecvLen, kServerCode, index, client->replies[index]))
    {
        client->error = "the game received a reply out of order or changed";
        return FALSE;
    }
    ++client->replies[index];
    return TRUE;
}

LRESULT CALLBACK TransportWindow(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WSA_READ: WSAMessage_Read(wParam, lParam); return 0;
    case SWM_SOCKETCLOSED: WSAMessage_Closed(wParam, lParam); return 0;
    case SWM_RECVSUCCESS: smDispatchReceived(Received); return 0;
    }
    return DefWindowProc(window, message, wParam, lParam);
}

// The peer's side of one connection: the game's packets, in order and whole, then its own burst of replies. The game
// names the connection in its first packet. It closes the connection once the game has everything.
void Peer(SOCKET connection, std::atomic<int> &failures, const std::atomic<bool> &finished)
{
    const DWORD timeout = 20000;
    setsockopt(connection, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char *>(&timeout), sizeof(timeout));
    std::vector<char> packet(smSOCKBUFF_SIZE);
    int index = -1;
    bool ok = true;
    for (int sequence = 0; ok && sequence < kGamePackets; ++sequence)
    {
        std::int32_t size = 0;
        ok = ReadExactly(connection, packet.data(), 8);
        std::memcpy(&size, packet.data(), 4);
        ok = ok && size >= 16 && size <= smSOCKBUFF_SIZE && ReadExactly(connection, packet.data() + 8, size - 8);
        if (ok && index < 0)
            std::memcpy(&index, packet.data() + 8, 4);
        ok = ok && Matches(packet.data(), size, kClientCode, index, sequence);
    }
    for (int sequence = 0; ok && sequence < kPeerPackets; ++sequence)
    {
        const auto bytes = Packet(kServerCode, index, sequence);
        ok = send(connection, bytes.data(), static_cast<int>(bytes.size()), 0) == static_cast<int>(bytes.size());
    }
    if (!ok)
        ++failures;
    while (!finished)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    closesocket(connection);
}
} // namespace

// The client's transport over loopback, its threads one pair a socket: 8 connections each send 200 packets through Send
// in one burst, which the peer reads in order and whole, the bursts leaving in fewer sends than packets; the peer
// answers each with 400 packets, which the game receives through the receive queue in each connection's order and
// whole.
int RunTransportClientTests()
{
    ClientState state;
    client = &state;
    InitializeCriticalSection(&cSection);
    WNDCLASSA windowClass{};
    windowClass.lpfnWndProc = TransportWindow;
    windowClass.hInstance = GetModuleHandle(nullptr);
    windowClass.lpszClassName = "PristonTransportClientTest";
    RegisterClassA(&windowClass);
    hwnd = CreateWindowA(windowClass.lpszClassName, "", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, windowClass.hInstance, nullptr);
    Require(hwnd != nullptr, "the test window was not created");
    InitGameSocket(FALSE);

    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int addressLength = sizeof(address);
    Require(listener != INVALID_SOCKET && bind(listener, reinterpret_cast<sockaddr *>(&address), sizeof(address)) == 0 &&
            listen(listener, kConnections) == 0 &&
            getsockname(listener, reinterpret_cast<sockaddr *>(&address), &addressLength) == 0,
        "the peer could not listen");
    const int port = ntohs(address.sin_port);

    std::atomic<int> failures{0};
    std::atomic<bool> finished{false};
    std::vector<std::thread> peers;
    std::thread acceptor([&] {
        for (int connection = 0; connection < kConnections; ++connection)
        {
            SOCKET accepted = accept(listener, nullptr, nullptr);
            if (accepted == INVALID_SOCKET)
            {
                ++failures;
                return;
            }
            peers.emplace_back(Peer, accepted, std::ref(failures), std::cref(finished));
        }
    });
    // A failed check leaves through here too: the peers stop before the error is reported.
    struct StopPeers
    {
        std::atomic<bool> &finished;
        SOCKET &listener;
        std::thread &acceptor;
        std::vector<std::thread> &peers;
        ~StopPeers()
        {
            finished = true;
            if (listener != INVALID_SOCKET)
                closesocket(listener);
            listener = INVALID_SOCKET;
            acceptor.join();
            for (auto &peer : peers)
                peer.join();
        }
    };
    std::unique_ptr<StopPeers> stopPeers(new StopPeers{finished, listener, acceptor, peers});
    char loopback[] = "127.0.0.1";
    for (int connection = 0; connection < kConnections; ++connection)
    {
        state.sockets[connection] = smConnectSock(loopback, static_cast<WORD>(port));
        Require(state.sockets[connection] != nullptr, "the game could not connect");
    }
    for (int connection = 0; connection < kConnections; ++connection)
        for (int sequence = 0; sequence < kGamePackets; ++sequence)
        {
            auto bytes = Packet(kClientCode, connection, sequence);
            Require(state.sockets[connection]->Send(bytes.data(), static_cast<int>(bytes.size()), TRUE),
                "the game could not queue a packet");
        }

    const auto done = [&state] {
        for (int connection = 0; connection < kConnections; ++connection)
            if (state.replies[connection] < kPeerPackets)
                return false;
        return true;
    };
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    MSG message{};
    while (!done() && state.error.empty() && std::chrono::steady_clock::now() < deadline)
    {
        while (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&message);
            DispatchMessage(&message);
        }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 5, QS_ALLINPUT);
    }
    if (!done())
        for (int connection = 0; connection < kConnections; ++connection)
        {
            smWINSOCK *socket = state.sockets[connection];
            u_long waiting = 0;
            ioctlsocket(socket->sock, FIONREAD, &waiting);
            std::fprintf(stderr, "connection %d: %d replies; %lu bytes waiting, new %d, sleep %d, wait read %d, post read %d\n",
                connection, state.replies[connection], waiting, socket->smRecvState.NewData, socket->smRecvState.Sleep,
                socket->WaitReadMessage, socket->PostReadMessage);
        }
    stopPeers.reset();

    int sends = 0;
    for (int connection = 0; connection < kConnections; ++connection)
    {
        sends += state.sockets[connection]->SendPacketCount;
        state.sockets[connection]->CloseSocket();
    }
    std::printf("%d connections: %d packets sent in %d sends, %d replies received in order\n", kConnections,
        kConnections * kGamePackets, sends, kConnections * kPeerPackets);
    DestroyWindow(hwnd);
    client = nullptr;

    Require(state.error.empty(), state.error);
    Require(failures == 0, "the peer did not receive the game's packets in order and whole");
    Require(done(), "the game did not receive every reply");
    Require(sends < kConnections * kGamePackets, "the game's bursts were not sent together");
    std::puts("The client's transport delivers every packet in order, and coalesces queued sends.");
    return 0;
}
