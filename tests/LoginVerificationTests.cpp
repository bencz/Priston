#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "game/world/playsub.h"
#include "game/world/field.h"
#include "Server/onserver.h"
#include "Server/database/GameDatabase.h"
#include "network/transport/smwsock.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

int Server_AllocMemory();
int Server_RemoveMemory();
int rsLogAccount(rsPLAYINFO *lpPlayInfo, char *szID, char *szPassword);
extern CRITICAL_SECTION cSendingSection;
extern int LogOnThread_Total;
extern STG_AREA *StageArea;

namespace
{
void Require(bool ok, const std::string &message)
{
    if (!ok)
        throw std::runtime_error(message);
}

using Clock = std::chrono::steady_clock;

double MedianSeconds(const std::string &id, const std::string &password, int expected)
{
    std::vector<double> times;
    for (int run = 0; run < 3; ++run)
    {
        const auto start = Clock::now();
        const int result = Priston::Database::AuthenticateGameAccount(id, password, true);
        times.push_back(std::chrono::duration<double>(Clock::now() - start).count());
        Require(result == expected, "account " + id + " answered " + std::to_string(result) + ", not " +
            std::to_string(expected));
    }
    std::sort(times.begin(), times.end());
    return times[1];
}

struct Login
{
    const char *id;
    const char *password;
    DWORD reply;
    int code;
};
} // namespace

// An unknown ID costs the same password derivation as a wrong password, and the server answers both alike; the
// checks of several logins run side by side.
int RunLoginVerificationTests()
{
    for (const char *file : {"login.sqlite3", "login.sqlite3-wal", "login.sqlite3-shm"})
        std::remove(file);
    Priston::Database::SetGameDatabaseLocation("login.sqlite3");
    // One account a login: a second login of an ID that is still connecting is refused as already connected.
    for (const char *id : {"known", "user1", "user2", "user3", "user4"})
        Priston::Database::CreateGameAccount(id, "secret");
    Require(Priston::Database::AuthenticateGameAccount("known", "secret", true) == 1, "the right password was refused");
    const double wrong = MedianSeconds("known", "wrong", -2);
    const double unknown = MedianSeconds("ghost", "wrong", -1);
    std::printf("wrong password %.1f ms, unknown ID %.1f ms\n", wrong * 1000.0, unknown * 1000.0);
    Require(unknown > wrong * 0.6, "an unknown ID is answered faster than a wrong password");

    Require(Server_AllocMemory(), "server memory");
    struct FreeServer { ~FreeServer() { Server_RemoveMemory(); } } freeServer;
    ZeroMemory(rsPlayInfo, sizeof(rsPLAYINFO) * CONNECTMAX);
    // The field areas the server's start creates; the login server reads the castle's.
    auto areas = std::make_unique<STG_AREA[]>(STAGE_AREA_MAX);
    StageArea = areas.get();
    ServerMode = TRUE;
    InitializeCriticalSection(&cSerSection);
    InitializeCriticalSection(&cSendingSection);

    const std::vector<Login> logins = {
        {"known", "secret", smTRANSCODE_ID_SETUSERINFO, 0},
        {"user1", "wrong", smTRANSCODE_FAILCONNECT, -2}, {"user2", "wrong", smTRANSCODE_FAILCONNECT, -2},
        {"user3", "wrong", smTRANSCODE_FAILCONNECT, -2}, {"user4", "wrong", smTRANSCODE_FAILCONNECT, -2},
        {"ghost1", "wrong", smTRANSCODE_FAILCONNECT, -2}, {"ghost2", "wrong", smTRANSCODE_FAILCONNECT, -2},
        {"ghost3", "wrong", smTRANSCODE_FAILCONNECT, -2}, {"ghost4", "wrong", smTRANSCODE_FAILCONNECT, -2},
    };
    const int count = static_cast<int>(logins.size());
    std::vector<std::unique_ptr<smWINSOCK>> sockets;
    const auto start = Clock::now();
    for (int index = 0; index < count; ++index)
    {
        auto socket = std::make_unique<smWINSOCK>();
        std::memset(static_cast<void *>(socket.get()), 0, sizeof(smWINSOCK));
        socket->sock = static_cast<SOCKET>(index + 1);
        socket->smSendState.Sucess = TRUE;
        rsPLAYINFO &player = rsPlayInfo[index];
        player.lpsmSock = socket.get();
        player.dwConnectCount = static_cast<DWORD>(index + 1);
        lstrcpy(player.szID, logins[index].id);
        char id[32], password[32];
        lstrcpy(id, logins[index].id);
        lstrcpy(password, logins[index].password);
            Require(rsLogAccount(&player, id, password) == TRUE, "a login was not queued");
        sockets.push_back(std::move(socket));
    }
    Require(LogOnThread_Total >= 2, "the logins are checked by one thread");

    auto answered = [&] {
        EnterCriticalSection(&cSendingSection);
        int replies = 0;
        for (const auto &socket : sockets)
            replies += socket->smSendState.Sucess == FALSE;
        LeaveCriticalSection(&cSendingSection);
        return replies;
    };
    const auto deadline = start + std::chrono::seconds(60);
    while (answered() < count && Clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    const double elapsed = std::chrono::duration<double>(Clock::now() - start).count();
    std::printf("%d logins with %d threads in %.1f ms\n", count, LogOnThread_Total, elapsed * 1000.0);
    Require(answered() == count, "a login was never answered");
    Require(elapsed < wrong * count * 0.7, "the logins were checked one after another");

    EnterCriticalSection(&cSerSection);
    EnterCriticalSection(&cSendingSection);
    for (int index = 0; index < count; ++index)
    {
        smWINSOCK &socket = *sockets[index];
        BYTE decoded[smSOCKBUFF_SIZE]{};
        DecodePacket2(reinterpret_cast<BYTE *>(socket.smSendState.Buff), decoded, socket.bEncXor);
        smTRANS_COMMAND reply{};
        std::memcpy(&reply, decoded, sizeof(reply));
        Require(static_cast<DWORD>(reply.code) == logins[index].reply,
            std::string("login ") + logins[index].id + "/" + logins[index].password + " got the wrong answer " +
            std::to_string(reply.code) + "/" + std::to_string(static_cast<int>(reply.WParam)));
        if (logins[index].reply == smTRANSCODE_FAILCONNECT)
            Require(static_cast<int>(reply.WParam) == logins[index].code,
                std::string("login ") + logins[index].id + " was refused with " +
                std::to_string(static_cast<int>(reply.WParam)));
    }
    LeaveCriticalSection(&cSendingSection);
    for (int index = 0; index < count; ++index)
    {
        ClearPacketSendQue(sockets[index].get());
        rsPlayInfo[index].lpsmSock = nullptr;
        sockets[index]->sock = 0;
    }
    LeaveCriticalSection(&cSerSection);
    StageArea = nullptr;
    std::printf("login verification passed\n");
    return 0;
}
