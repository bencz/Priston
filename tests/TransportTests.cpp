#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "game/world/playsub.h"
#include "game/world/field.h"
#include "Server/onserver.h"
#include "network/transport/smwsock.h"
#include "TransportTestPackets.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

int Server_AllocMemory();
int Server_RemoveMemory();
BOOL InitBindSock(int port);
void CloseBindSock();
int WSAMessage_Accept(WPARAM wParam, LPARAM lParam);
int WSAMessage_Read(WPARAM wParam, LPARAM lParam);
int WSAMessage_Closed(WPARAM wParam, LPARAM lParam);
extern HWND hwnd;

namespace
{
using namespace TransportTestPackets;
void Require(bool ok, const std::string &message)
{
    if (!ok)
        throw std::runtime_error(message);
}

constexpr int kClients = 16;
constexpr int kClientPackets = 400;
constexpr int kServerPackets = 150;
struct ServerState
{
    int received[kClients] = {};
    smWINSOCK *sockets[kClients] = {};
    bool replied[kClients] = {};
    std::string error;
};
ServerState *server = nullptr;

// The server side of a received packet: it must be the sender's next one, whole; after a client's last one the server
// answers with a burst of packets through Send, most of which wait behind the first.
int Received(smTHREADSOCK *SockInfo)
{
    // The receive state as the threads used to leave it: an encrypted packet's handler bounds it by BuffCnt.
    int code = 0;
    std::memcpy(&code, SockInfo->Buff + 4, 4);
    if (SockInfo->BuffCnt != SockInfo->RecvLen || !SockInfo->Sucess || SockInfo->RecvCode != code)
    {
        server->error = "a packet was dispatched without its receive state";
        return FALSE;
    }
    int sender = -1, sequence = -1;
    std::memcpy(&sender, SockInfo->Buff + 8, 4);
    std::memcpy(&sequence, SockInfo->Buff + 12, 4);
    if (sender < 0 || sender >= kClients || sequence != server->received[sender] ||
        !Matches(SockInfo->Buff, SockInfo->RecvLen, kClientCode, sender, sequence))
    {
        server->error = "the server received a packet out of order or changed";
        return FALSE;
    }
    server->sockets[sender] = SockInfo->smMySock;
    if (++server->received[sender] == kClientPackets)
    {
        for (int reply = 0; reply < kServerPackets; ++reply)
        {
            auto bytes = Packet(kServerCode, sender, reply);
            if (!SockInfo->smMySock->Send(bytes.data(), static_cast<int>(bytes.size()), TRUE))
                server->error = "the server could not queue a reply";
        }
        server->replied[sender] = true;
    }
    return TRUE;
}

LRESULT CALLBACK TransportWindow(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WSA_ACCEPT: WSAMessage_Accept(wParam, lParam); return 0;
    case WSA_READ: WSAMessage_Read(wParam, lParam); return 0;
    case SWM_SOCKETCLOSED: WSAMessage_Closed(wParam, lParam); return 0;
    case SWM_RECVSUCCESS: smDispatchReceived(Received); return 0;
    }
    return DefWindowProc(window, message, wParam, lParam);
}


// A client: connects, sends its packets in small bursts, then reads the server's burst and checks every packet.
std::atomic<int> clientReplies[kClients];

void Client(int index, int port, std::atomic<int> &finished, std::atomic<int> &failures)
{
    SOCKET socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    // A reply that never comes fails the client instead of holding the test.
    const DWORD timeout = 20000;
    setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char *>(&timeout), sizeof(timeout));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<u_short>(port));
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bool ok = socket != INVALID_SOCKET && connect(socket, reinterpret_cast<sockaddr *>(&address), sizeof(address)) == 0;
    for (int sequence = 0; ok && sequence < kClientPackets; ++sequence)
    {
        const auto bytes = Packet(kClientCode, index, sequence);
        ok = send(socket, bytes.data(), static_cast<int>(bytes.size()), 0) == static_cast<int>(bytes.size());
        if (sequence % 50 == 49)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    // The server's own packets (its version on connect) come before the replies.
    std::vector<char> packet(smSOCKBUFF_SIZE);
    for (int sequence = 0; ok && sequence < kServerPackets;)
    {
        std::int32_t size = 0;
        std::uint32_t code = 0;
        ok = ReadExactly(socket, packet.data(), 8);
        std::memcpy(&size, packet.data(), 4);
        std::memcpy(&code, packet.data() + 4, 4);
        ok = ok && size >= 8 && size <= smSOCKBUFF_SIZE && ReadExactly(socket, packet.data() + 8, size - 8);
        if (ok && code == kServerCode)
            ok = Matches(packet.data(), size, kServerCode, index, sequence++);
        clientReplies[index] = sequence;
    }
    if (!ok)
        ++failures;
    if (socket != INVALID_SOCKET)
        closesocket(socket);
    ++finished;
}
} // namespace

// A socket whose send buffer is busy queues important packets up to 256 KB and refuses the rest, counting the error;
// a packet that is not important is refused while the buffer is busy.
void QueueLimit()
{
    auto busy = std::make_unique<smWINSOCK>();
    std::memset(static_cast<void *>(busy.get()), 0, sizeof(smWINSOCK));
    busy->sock = 1;
    std::vector<char> packet(1000, 'x');
    int queued = 0;
    while (busy->Send(packet.data(), static_cast<int>(packet.size()), TRUE))
        ++queued;
    Require(queued == 256 * 1024 / 1000 && busy->PacketSendQueCnt == queued && busy->SendPacketErrorCount == 1,
        "a busy socket's queue did not stop at 256 KB");
    Require(!busy->Send(packet.data(), static_cast<int>(packet.size()), FALSE) && busy->PacketSendQueCnt == queued,
        "a packet that is not important was queued behind a busy buffer");
    ClearPacketSendQue(busy.get());
    Require(busy->PacketSendQueCnt == 0, "clearing a socket's queue left packets");
    busy->sock = 0;
}

// The server's transport over loopback: 16 clients each send 400 packets of mixed sizes, which the main thread receives
// through the receive queue in each connection's order and whole; the server answers each with 150 packets sent
// through Send in one burst, which every client reads in order and whole, the burst leaving in fewer sends than
// packets.
int RunTransportServerTests()
{
    ServerState state;
    server = &state;
    Require(Server_AllocMemory(), "server memory");
    struct FreeServer { ~FreeServer() { Server_RemoveMemory(); } } freeServer;
    ZeroMemory(rsPlayInfo, sizeof(rsPLAYINFO) * CONNECTMAX);
    dwPlayServTime = GetCurrentTime();
    // The server's role and lock, which its start and its window's creation set.
    ServerMode = TRUE;
    InitializeCriticalSection(&cSerSection);

    WNDCLASSA windowClass{};
    windowClass.lpfnWndProc = TransportWindow;
    windowClass.hInstance = GetModuleHandle(nullptr);
    windowClass.lpszClassName = "PristonTransportTest";
    RegisterClassA(&windowClass);
    hwnd = CreateWindowA(windowClass.lpszClassName, "", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, windowClass.hInstance, nullptr);
    Require(hwnd != nullptr, "the test window was not created");
    InitGameSocket(TRUE);
    QueueLimit();
    int port = 0;
    for (int candidate = 47000; candidate < 47100 && !port; ++candidate)
        if (InitBindSock(candidate))
            port = candidate;
    Require(port != 0, "no loopback port to listen on");

    std::atomic<int> finished{0}, failures{0};
    std::vector<std::thread> clients;
    for (int index = 0; index < kClients; ++index)
        clients.emplace_back(Client, index, port, std::ref(finished), std::ref(failures));
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    MSG message{};
    while (finished < kClients && std::chrono::steady_clock::now() < deadline)
    {
        while (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&message);
            DispatchMessage(&message);
        }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 5, QS_ALLINPUT);
    }
    if (finished < kClients)
        for (int index = 0; index < kClients; ++index)
        {
            smWINSOCK *socket = state.sockets[index];
            if (socket)
                std::fprintf(stderr, "client %d: %d replies; server socket queued %d, free %d, new %d, sleep %d, route %p, %d sends\n",
                    index, clientReplies[index].load(), socket->PacketSendQueCnt, socket->smSendState.Sucess,
                    socket->smSendState.NewData, socket->smSendState.Sleep, static_cast<void *>(socket->lpsmSendRoute),
                    socket->SendPacketCount);
        }
    for (auto &client : clients)
        client.join();

    int sends = 0;
    for (int index = 0; index < kClients; ++index)
        if (state.sockets[index])
            sends += state.sockets[index]->SendPacketCount;
    std::printf("%d clients: %d packets received in order, %d sent in %d sends\n", kClients, kClients * kClientPackets,
        kClients * kServerPackets, sends);
    CloseBindSock();
    for (int index = 0; index < kClients; ++index)
        if (state.sockets[index] && state.sockets[index]->sock)
            state.sockets[index]->CloseSocket();
    DestroyWindow(hwnd);
    server = nullptr;

    Require(state.error.empty(), state.error);
    Require(finished == kClients && failures == 0, "a client did not receive the server's packets in order and whole");
    for (int index = 0; index < kClients; ++index)
        Require(state.received[index] == kClientPackets && state.replied[index], "the server missed a client's packets");
    Require(sends < kClients * kServerPackets, "the server's bursts were not sent together");
    std::puts("The transport delivers every packet in order, and coalesces queued sends.");
    return 0;
}
