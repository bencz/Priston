#include "persistence/FileWriteQueue.h"
#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "game/world/playsub.h"
#include "game/world/field.h"
#include "network/dispatch/netplay.h"
#include "Server/onserver.h"
#include "Server/svr_Damage.h"
#include "serialization/ZeroRunCodec.h"
#include "persistence/characters/record.h"
#include "Server/ServerRelay.h"
#include "game/economy/Fees.h"
#include "app/config/fileread.h"
#include "Server/Gamesql.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

extern int DefaultItemCount;
extern sDEF_ITEMINFO* DefaultItems;

int Server_AllocMemory();
int Server_RemoveMemory();

namespace
{
void Require(bool ok, const std::string& message)
{
    if (!ok) throw std::runtime_error(message);
}

std::unique_ptr<smWINSOCK> Socket(const char* address, DWORD port, DWORD peer)
{
    auto socket = std::make_unique<smWINSOCK>();
    std::memset(static_cast<void*>(socket.get()), 0, sizeof(smWINSOCK));
    std::strncpy(socket->szIPAddr, address, sizeof(socket->szIPAddr) - 1);
    socket->dwPort = port;
    socket->acc_sin.sin_addr.S_un.S_addr = peer;
    return socket;
}

std::unique_ptr<rsPLAYINFO> Player()
{
    auto player = std::make_unique<rsPLAYINFO>();
    ZeroMemory(player.get(), sizeof(rsPLAYINFO));
    return player;
}

void TestReconnect()
{
    constexpr DWORD serial = 0x1234;
    constexpr DWORD home = 0x0100007F, elsewhere = 0x0200007F;
    auto sessionSocket = Socket("10.0.0.1", 10007, home);
    auto requesterSocket = Socket("10.0.0.1", 10007, home);
    auto session = Player();
    auto requester = Player();
    session->lpsmSock = sessionSocket.get();
    session->TransInfoFlag = TRUE;
    session->dwObjectSerial = serial;
    requester->lpsmSock = requesterSocket.get();

    Require(!rsReconnectMatches(*session, *requester, serial, 0, 0),
        "a session without a reconnect key was resumed");

    // The key is drawn without sending when the session has no socket.
    session->lpsmSock = nullptr;
    Require(rsIssueReconnectKey(session.get()) == FALSE, "a key was sent without a socket");
    const DWORD low = session->dwReconnectKey[0], high = session->dwReconnectKey[1];
    Require(low || high, "the reconnect key is zero");
    rsIssueReconnectKey(session.get());
    Require(session->dwReconnectKey[0] != low || session->dwReconnectKey[1] != high,
        "two reconnect keys were equal");
    session->lpsmSock = sessionSocket.get();
    const DWORD keyLow = session->dwReconnectKey[0], keyHigh = session->dwReconnectKey[1];

    Require(rsReconnectMatches(*session, *requester, serial, keyLow, keyHigh),
        "the owner's reconnect was refused");
    Require(!rsReconnectMatches(*session, *requester, serial, keyLow ^ 1, keyHigh),
        "a reconnect with a wrong key low word took over the session");
    Require(!rsReconnectMatches(*session, *requester, serial, keyLow, keyHigh ^ 0x80000000u),
        "a reconnect with a wrong key high word took over the session");
    Require(!rsReconnectMatches(*session, *requester, serial, 0, 0),
        "a reconnect with the serial alone took over the session");
    Require(!rsReconnectMatches(*session, *requester, serial + 1, keyLow, keyHigh),
        "a reconnect named another serial");
    Require(!rsReconnectMatches(*session, *session, serial, keyLow, keyHigh),
        "a session resumed itself");
    requesterSocket->acc_sin.sin_addr.S_un.S_addr = elsewhere;
    Require(!rsReconnectMatches(*session, *requester, serial, keyLow, keyHigh),
        "a reconnect from another address took over the session");
    requesterSocket->acc_sin.sin_addr.S_un.S_addr = home;
    session->TransInfoFlag = FALSE;
    Require(!rsReconnectMatches(*session, *requester, serial, keyLow, keyHigh),
        "a session not yet established was resumed");

    // The client returns the key the server at that address sent, on a new
    // socket to the same server, and nothing to another server.
    auto oldSocket = Socket("10.0.0.1", 10007, home);
    StoreReconnectKey(oldSocket.get(), keyLow, keyHigh);
    auto newSocket = Socket("10.0.0.1", 10007, home);
    const smTRANS_COMMAND request = ContinueServerCommand(serial, newSocket.get());
    Require(request.code == smTRANSCODE_CONT_OBJSERIAL && static_cast<DWORD>(request.WParam) == serial &&
        static_cast<DWORD>(request.LParam) == keyLow && static_cast<DWORD>(request.SParam) == keyHigh,
        "the reconnect request did not carry the server's key");
    auto otherServer = Socket("10.0.0.1", 10009, home);
    const smTRANS_COMMAND other = ContinueServerCommand(serial, otherServer.get());
    Require(other.LParam == 0 && other.SParam == 0, "a server's key was sent to another server");
}

void TestLevelReports()
{
    auto player = Player();
    player->smCharInfo.Level = 40;

    // Without the record (another server's session) only the range applies.
    Require(rsLevelLimit(*player) == CHAR_LEVEL_MAX, "a server without the record limited the level");
    Require(rsAcceptedLevel(player.get(), 41) == 41, "a level report in range was refused");
    Require(rsAcceptedLevel(player.get(), 0) == 40, "level 0 was accepted");
    Require(rsAcceptedLevel(player.get(), -5) == 40, "a negative level was accepted");
    Require(rsAcceptedLevel(player.get(), CHAR_LEVEL_MAX + 1) == 40, "a level above the maximum was accepted");

    // With the record: the experience at load, the awards sent and the
    // experience items delivered bound the level.
    player->spLevel_Start = 40;
    player->spExp_Start = ExpLevelTable[39];
    Require(rsLevelLimit(*player) == 40, "the level at load is not the limit");
    Require(rsAcceptedLevel(player.get(), 40) == 40, "the current level was refused");
    Require(rsAcceptedLevel(player.get(), 39) == 39, "a lower level was refused");
    Require(rsAcceptedLevel(player.get(), 41) == 40, "a level without the experience for it was accepted");
    Require(rsAcceptedLevel(player.get(), 200) == 40, "an inflated level was accepted");

    player->spEXP_Out = static_cast<std::int64_t>(ExpLevelTable[41] - ExpLevelTable[39]);
    Require(rsLevelLimit(*player) == 42, "the awards sent did not raise the limit");
    Require(rsAcceptedLevel(player.get(), 42) == 42, "a level reached by awards was refused");
    Require(rsAcceptedLevel(player.get(), 43) == 40, "a level beyond the awards was accepted");

    player->dwGameServerExp[0] = static_cast<std::int64_t>(ExpLevelTable[42] - ExpLevelTable[41]);
    Require(rsLevelLimit(*player) == 43, "delivered experience items did not raise the limit");
    Require(rsAcceptedLevel(player.get(), 43) == 43, "a level reached by an experience item was refused");

    // Play data carries the level of every character up to the cap.
    smTRANS_PLAYDATA playData{};
    playData.Level = CHAR_LEVEL_MAX;
    auto veteran = Player();
    veteran->smCharInfo.Level = CHAR_LEVEL_MAX - 1;
    Require(playData.Level == CHAR_LEVEL_MAX && rsAcceptedLevel(veteran.get(), playData.Level) == CHAR_LEVEL_MAX,
        "play data cannot carry the highest level");
}

// A packet one server sends another through the client opens only as sealed: a changed byte, a replay, another
// server key or a malformed size is refused, and the packets only servers send are marked as such.
void TestServerRelay()
{
    namespace Relay = Priston::ServerRelay;
    Require(Relay::Init({}), "the relay key could not be made");
    smTRANS_COMMAND admin{};
    admin.size = sizeof(admin);
    admin.code = smTRANSCODE_AGING_DATA;
    admin.WParam = 10;

    TRANS_SEND_DATASERVER first{}, second{};
    Require(Relay::Seal(smTRANSCODE_SEND_DATASERVER, &admin, first) &&
        Relay::Seal(smTRANSCODE_SEND_DATASERVER, &admin, second), "a relay could not be sealed");
    SERVER_RELAY_SEQUENCE session{};
    smTRANS_COMMAND opened{};
    Require(Relay::Open(session, &first, first.size, &opened, sizeof(opened)) && opened.code == admin.code &&
        opened.WParam == 10, "a sealed relay did not open to its packet");
    Require(!Relay::Open(session, &first, first.size, &opened, sizeof(opened)), "a relay opened twice");
    Require(Relay::Open(session, &second, second.size, &opened, sizeof(opened)), "the next relay was refused");

    TRANS_SEND_DATASERVER forged{};
    Require(Relay::Seal(smTRANSCODE_SEND_DATASERVER, &admin, forged), "a relay could not be sealed");
    reinterpret_cast<smTRANS_COMMAND*>(forged.szBuff)->WParam = 4;
    Require(!Relay::Open(session, &forged, forged.size, &opened, sizeof(opened)), "a changed packet opened");
    TRANS_SEND_DATASERVER rerouted{};
    Require(Relay::Seal(smTRANSCODE_SEND_DATASERVER, &admin, rerouted), "a relay could not be sealed");
    rerouted.code = smTRANSCODE_SEND_AREASERVER;
    Require(!Relay::Open(session, &rerouted, rerouted.size, &opened, sizeof(opened)), "a relay opened on another route");
    TRANS_SEND_DATASERVER shortened{};
    Require(Relay::Seal(smTRANSCODE_SEND_DATASERVER, &admin, shortened), "a relay could not be sealed");
    Require(!Relay::Open(session, &shortened, shortened.size - 4, &opened, sizeof(opened)) &&
        !Relay::Open(session, &shortened, shortened.size, &opened, sizeof(opened) - 4),
        "a relay opened with a size that is not its packet's");

    TRANS_SEND_DATASERVER oldKey{};
    Require(Relay::Seal(smTRANSCODE_SEND_DATASERVER, &admin, oldKey), "a relay could not be sealed");
    Require(Relay::Init("00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff") &&
        !Relay::Init("0011") && !Relay::Init(std::string(64, 'g')), "a malformed relay key was accepted");
    SERVER_RELAY_SEQUENCE fresh{};
    Require(!Relay::Open(fresh, &oldKey, oldKey.size, &opened, sizeof(opened)), "a relay sealed with another key opened");

    std::vector<char> big(sizeof(first.szBuff) + 8, 0);
    *reinterpret_cast<int*>(big.data()) = static_cast<int>(big.size());
    Require(!Relay::Seal(smTRANSCODE_SEND_DATASERVER, big.data(), first), "a packet larger than a relay was sealed");

    Require(Relay::ServerOnly(smTRANSCODE_AGING_DATA) && Relay::ServerOnly(smTRANSCODE_FORCEORB_DATA) &&
        Relay::ServerOnly(smTRANSCODE_UPDATE_SERVER_PARAM) && !Relay::ServerOnly(smTRANSCODE_GETPLAYERINFO) &&
        Relay::IsRoute(smTRANSCODE_SEND_AREASERVER) && !Relay::IsRoute(smTRANSCODE_AGING_DATA),
        "the server-only packets or the relay routes changed");
    Require(Relay::Init({}), "the relay key could not be made");
}

// A payment names the service and the server charges it from the fee table with the castle tax; learning a skill
// counts the point on the server, and a service outside the tables or a skill at its last point is refused.
void TestPayments()
{
    namespace Fees = Priston::Fees;
    auto player = Player();
    player->ServerMoney = 100000;
    player->bSkillPoint[3] = 2;
    const int savedTax = rsBlessCastle.Tax;
    rsBlessCastle.Tax = 10;
    const auto pay = [&](Fees::Payment payment, int index) {
        smTRANS_COMMAND command{};
        command.size = sizeof(command);
        command.code = smTRANSCODE_PAYMENT_MONEY;
        command.WParam = static_cast<int>(payment);
        command.LParam = index;
        return rsRecvPaymentMoney(player.get(), &command) != FALSE;
    };
    const int learn = (Fees::SkillLearnBase[3] + Fees::SkillLearnStep[3] * 2) * 110 / 100;
    const bool learned = pay(Fees::Payment::SkillLearning, 3) && player->ServerMoney == 100000 - learn &&
        player->bSkillPoint[3] == 3;
    const bool warped = pay(Fees::Payment::WarpGate, 1) && player->ServerMoney == 100000 - learn - 330;
    player->bSkillPoint[5] = 10;
    const bool refused = !pay(Fees::Payment::Teleport, 9) && !pay(Fees::Payment::SkillLearning, 5) &&
        !pay(Fees::Payment::SkillLearning, SKILL_SLOT_COUNT) && !pay(static_cast<Fees::Payment>(7), 0) &&
        player->ServerMoney == 100000 - learn - 330;
    rsBlessCastle.Tax = savedTax;
    Require(learned, "learning a skill was not charged from the fee table or did not count the point");
    Require(warped, "a warp gate was not charged with the castle tax");
    Require(refused, "a payment outside the tables was charged");

    // A repair is charged on the server from the item's definition: its price or the 20% of an item made for a
    // class, with the client's formula and no castle tax.
    Require(Fees::Repair(10000, 50, 100) == 468 && Fees::Repair(10000, 100, 100) == 0 && Fees::Repair(10000, 0, 100) == 928,
        "the repair formula changed");
    // A unique definition of the same code comes first and carries another price; the ordinary one is priced.
    auto definitions = std::make_unique<sDEF_ITEMINFO[]>(2);
    std::memset(definitions.get(), 0, sizeof(sDEF_ITEMINFO) * 2);
    definitions[0].Item.CODE = sinWA1 | sin05;
    definitions[0].Item.Price = 500;
    definitions[0].Item.UniqueItem = ITEM_UNIQUE_CODE_QUEST;
    definitions[1].Item.CODE = sinWA1 | sin05;
    definitions[1].Item.Price = 10000;
    sDEF_ITEMINFO* const savedItems = DefaultItems;
    const int savedCount = DefaultItemCount;
    DefaultItems = definitions.get();
    DefaultItemCount = 2;
    rsIndexDefaultItems();
    const auto repair = [&](DWORD code, int price, int durability, int maxDurability) {
        smTRANS_COMMAND command{};
        command.WParam = static_cast<int>(Fees::Payment::Repair);
        command.LParam = static_cast<int>(code);
        command.SParam = price;
        command.EParam = (durability & 0xFFFF) | ((maxDurability & 0xFFFF) << 16);
        return rsRecvPaymentMoney(player.get(), &command) != FALSE;
    };
    rsBlessCastle.Tax = 10;
    const int before = player->ServerMoney;
    const bool repaired = repair(sinWA1 | sin05, 12000, 50, 100) && player->ServerMoney == before - Fees::Repair(12000, 50, 100);
    const bool forged = !repair(sinWA1 | sin05, 500, 50, 100) && !repair(sinWA1 | sin06, 10000, 50, 100) &&
        !repair(sinWA1 | sin05, 10000, 120, 100) && player->ServerMoney == before - Fees::Repair(12000, 50, 100);
    rsBlessCastle.Tax = savedTax;
    DefaultItems = savedItems;
    DefaultItemCount = savedCount;
    rsIndexDefaultItems();
    Require(repaired, "a repair was not charged from the item's definition");
    Require(forged, "a repair with a forged price, an unknown item or a durability past its maximum was charged");

    // A force orb is priced per sheltom from the same table, magic sheltoms alike; nothing else costs.
    Require(Fees::ForceOrbFee(sinOS1 | sin05) == 4000 && Fees::ForceOrbFee(sinOS1 | sin22) == 500 &&
        Fees::ForceOrbFee(sinOS1 | sin14) == 80000 && Fees::ForceOrbFee(sinOS1 | sin15) == 0 &&
        Fees::ForceOrbFee((sinOS1 | sin05) + 1) == 0, "the force orb fee left the table");
    Require(Fees::Smelting(sinPR1 | sin03) == Fees::SmeltingOre && Fees::Smelting(sinPR2 | sin01) == Fees::SmeltingCrystal &&
        Fees::Smelting(sinOS1 | sin01) == 0 && Fees::Manufacture(30000) == 10000,
        "smelting or manufacture is not priced by what it uses");
}

// A soul stone whose monster is not loaded, or any stone used where no field is, is handed back; the summon read
// the unresolved monster through a null pointer and took the server down.
void TestSoulStoneWithoutMonster()
{
    auto player = Player();
    // The server's stage table, as start-up allocates it before any field is read.
    STG_AREA* previousStages = StageArea;
    auto stages = std::make_unique<STG_AREA[]>(STAGE_AREA_MAX);
    StageArea = stages.get();
    struct Restore { STG_AREA* stages; ~Restore() { StageArea = stages; } } restore{previousStages};
    for (DWORD stone = sin01; stone <= sin09; stone += sin01)
        Require(OpenEnemyMonsterFromCristal(sinGP2 | stone, 0, 0, 0, player.get()) == -1,
            "a soul stone without its monster was not handed back");
    Require(OpenEnemyMonsterFromCristal(sinGP2 | sin10, 0, 0, 0, player.get()) == -1,
        "a stone outside the soul stone tables was not handed back");
}

void TestCharacterReports()
{
    auto player = Player();
    std::strcpy(player->smCharInfo.szName, "Someone");
    Require(rsCharacterMatchesRecord(*player), "a server without the record refused a character report");
    std::strcpy(player->szName, "Owner");
    Require(!rsCharacterMatchesRecord(*player), "a report named another character than the one loaded");
    std::strcpy(player->smCharInfo.szName, "owner");
    Require(rsCharacterMatchesRecord(*player), "the loaded character's own report was refused");
}

void TestPartyJoins()
{
    constexpr DWORD inviter = 0x2001, stranger = 0x2002;
    auto player = Player();
    Require(!rsAcceptsPartyJoin(player.get(), inviter), "a join without a request was accepted");
    Require(!rsAcceptsPartyJoin(player.get(), 0), "a join naming no one was accepted");
    player->dwPartyInviteSerial = inviter;
    Require(!rsAcceptsPartyJoin(player.get(), stranger), "a join named someone who sent no request");
    Require(rsAcceptsPartyJoin(player.get(), inviter), "the answer to a request was refused");
    Require(!rsAcceptsPartyJoin(player.get(), inviter), "one request was answered twice");
}

void TestSaturatedLife()
{
    int life = 1000;
    AddSaturated(life, -40000);
    Require(life == -39000, "a hit larger than a short no longer fits the widened life");
    life = 30000;
    AddSaturated(life, 5000);
    Require(life == 35000, "life is still held to 16 bits");
    life = 2147483000;
    AddSaturated(life, 5000);
    Require(life == 2147483647, "a heal past the 32-bit range wrapped negative");
    life = -2147483000;
    AddSaturated(life, -5000);
    Require(life == -2147483647 - 1, "a hit past the 32-bit range wrapped into a heal");
    life = 500;
    AddSaturated(life, -200);
    Require(life == 300, "an ordinary hit changed");
    Require(SaturateShort(60000) == 32767 && SaturateShort(-60000) == -32768 && SaturateShort(1234) == 1234,
        "SaturateShort does not saturate");
    Require(AddPercentSaturated(25000, 180) == 70000, "the quest arena's life is still held to 30000");
    Require(AddPercentSaturated(2000000000, 180) == 2147483647, "a scaled life wrapped past the 32-bit range");
    Require(AddPercentSaturated(400, 0) == 400 && AddPercentSaturated(401, 15) == 461, "an ordinary scale changed");
    Require(LifeShare(9500000, 10000000, 511) == 485, "a boss's life bar wrapped past the int range");
    Require(LifeShare(50, 200, 100) == 25, "an ordinary life share changed");
}

void TestFieldEntry()
{
    auto player = Player();
    player->smCharInfo.Level = FieldLimitLevel_Table[15] - 1;
    player->smCharInfo.JOB_CODE = JOBCODE_FIGHTER;
    smTRANS_COMMAND warp{};
    Require(rsFieldEntryWarp(*player, 15, warp) && warp.code == smTRANSCODE_WARPFIELD &&
            warp.size == sizeof(smTRANS_COMMAND) && warp.WParam == START_FIELD_NUM &&
            warp.SParam == StartTownPosition(JOBCODE_FIGHTER).x && warp.LParam == StartTownPosition(JOBCODE_FIGHTER).z,
        "a player below a field's entry level stays in it");
    player->smCharInfo.JOB_CODE = JOBCODE_PRIESTESS;
    Require(rsFieldEntryWarp(*player, 15, warp) && warp.WParam == START_FIELD_MORYON,
        "a Morion player is not sent to Pillai");
    player->smCharInfo.Level = FieldLimitLevel_Table[15];
    Require(!rsFieldEntryWarp(*player, 15, warp), "a player at a field's entry level is sent away");
    player->smCharInfo.Level = 1;
    Require(!rsFieldEntryWarp(*player, 3, warp) && !rsFieldEntryWarp(*player, 16, warp),
        "a town or a field placed by a GM sends the player away");
    player->AdminPlacedField = 15;
    Require(!rsFieldEntryWarp(*player, 15, warp), "a player a GM called into a field is sent away");
    Require(rsFieldEntryWarp(*player, 22, warp), "a GM's call opens other fields");
    player->AdminPlacedField = 0;
    player->AdminMode = 1;
    Require(!rsFieldEntryWarp(*player, 15, warp), "an administrator is sent away");
}

void TestExperienceGainCheck()
{
    std::int64_t none[8]{};
    Require(ExperienceGainExplained(2000000, 1500000, none), "a gain the kill awards explain was rejected");
    Require(!ExperienceGainExplained(2000000, 0, none), "an unexplained gain was accepted");
    Require(!ExperienceGainExplained(2000000, -1, none), "a negative report was accepted");
    std::int64_t gift[8]{};
    gift[0] = 2000000;
    Require(ExperienceGainExplained(2000000, 0, gift), "a post-box experience gift rejected the save");
    gift[0] = 500000;
    Require(!ExperienceGainExplained(4000000, 0, gift), "a gift explained more than it delivered");
}

void TestPlayerKillReports()
{
    namespace fs = std::filesystem;
    Require(Server_AllocMemory(), "server memory");
    struct FreeServer { ~FreeServer() { Server_RemoveMemory(); } } freeServer;
    ZeroMemory(rsPlayInfo, sizeof(rsPLAYINFO) * CONNECTMAX);
    auto socket = Socket("10.0.0.2", 10007, 0x0100007F);
    rsPLAYINFO& killer = rsPlayInfo[3];
    killer.lpsmSock = socket.get();
    killer.dwObjectSerial = 0x3003;
    std::strcpy(killer.szID, "killerid");
    std::strcpy(killer.szName, "Killer");
    auto victim = Player();
    std::strcpy(victim->szID, "victimid");
    std::strcpy(victim->szName, "Victim");
    fs::remove_all("PK_LOG");

    Require(!rsLogPlayerKilling(*victim, 0), "a kill report naming no killer was logged");
    Require(!rsLogPlayerKilling(*victim, 0x3004), "a kill report naming a player who is not connected was logged");
    Priston::Persistence::FileWriteQueue::Instance().Flush();
    Require(!fs::exists("PK_LOG"), "a refused kill report wrote the log");
    Require(rsLogPlayerKilling(*victim, killer.dwObjectSerial), "a kill by a connected player was not logged");
    Priston::Persistence::FileWriteQueue::Instance().Flush();
    std::string logged;
    for(const auto& entry : fs::directory_iterator("PK_LOG"))
    {
        std::ifstream file(entry.path(), std::ios::binary);
        std::ostringstream text;
        text << file.rdbuf();
        logged += text.str();
    }
    fs::remove_all("PK_LOG");
    Require(logged.find("(Name : Victim)is killed by (ID : killerid) (Name : Killer)") != std::string::npos,
        "the kill log does not name the victim and the killer");
}
}

int rsAddBackListID(char* szID, DWORD dwTime);
int RecvTradeItems(TRANS_TRADEITEMS* lpTransTradeItems, sTRADE* lpTrade);
DWORD rsCheckBackListID(char* szID);
extern TRANS_SERVER_LIST TransServerList;

namespace
{
template <typename T> struct Saved
{
    T& live;
    std::unique_ptr<unsigned char[]> copy{new unsigned char[sizeof(T)]};
    explicit Saved(T& value) : live(value) { std::memcpy(copy.get(), &live, sizeof(T)); }
    ~Saved() { std::memcpy(&live, copy.get(), sizeof(T)); }
};

void TestAdministration()
{
    Saved<rsSERVER_CONFIG> savedServer(rsServerConfig);
    rsServerConfig.DebugIP_Count = 0;
    rsServerConfig.DebugID_Count = 0;

    auto player = Player();
    std::strcpy(player->szID, "player");
    Require(!rsAdminAuthorized(player.get()) && !rsGrantAdminMode(player.get()) && player->AdminMode == 0,
        "an account no list names was made an administrator");
    const bool blocked = !rsCheckAdminPlayer(player.get()) && player->BlockTime != 0 && rsCheckBackListID(player->szID);
    std::filesystem::remove_all("BlackUser");
    std::filesystem::remove_all("LogFile");
    Require(blocked, "an administration request from an unlisted account was not blocked");

    auto unknown = Player();
    Require(!rsCheckAdminPlayer(unknown.get()) && unknown->BlockTime == 0,
        "a request before the account is known blocked someone");

    std::strcpy(rsServerConfig.szDebugID[0], "alebencz");
    rsServerConfig.DebugID_Count = 1;
    auto listed = Player();
    std::strcpy(listed->szID, "ALEBENCZ");
    Require(rsGrantAdminMode(listed.get()) && listed->AdminMode == 1 && rsCheckAdminPlayer(listed.get()) &&
            listed->BlockTime == 0,
        "an account *DEBUG_ID names was not granted administration");
    listed->AdminMode = 4;
    Require(rsGrantAdminMode(listed.get()) && listed->AdminMode == 4, "a grant lowered a raised administration");

    auto socket = Socket("10.0.0.7", 10007, 0x0700000A);
    auto byAddress = Player();
    byAddress->lpsmSock = socket.get();
    std::strcpy(rsServerConfig.szDebugIP[0], "10.0.0.");
    rsServerConfig.DebugIP_Count = 1;
    Require(rsAdminAuthorized(byAddress.get()), "an address *DEBUG_IP names was refused");
    rsServerConfig.DebugIP_Count = 0;
    Require(!rsAdminAuthorized(byAddress.get()), "an unlisted address was authorized");
    byAddress->AdminIP = TRUE;
    Require(rsAdminAuthorized(byAddress.get()), "an administrator address was refused");
}

void TestQuestRewardsOnce()
{
    Require(DefaultItemCount == 0, "the reward test expects no item definitions loaded");
    auto socket = Socket("10.0.0.9", 10007, 0x0900000A);
    auto player = Player();
    player->lpsmSock = socket.get();
    player->smCharInfo.Level = 80;
    smTRANS_COMMAND command{};
    command.WParam = SIN_QUEST_CODE_LEVEL85;
    rsGetQuestCommand(player.get(), &command);
    Require(player->spQuestRewardLog == 0, "a level 85 reward was recorded below level 85");
    player->smCharInfo.Level = 85;
    Require(rsGetQuestCommand(player.get(), &command) && player->spQuestRewardLog != 0,
        "the level 85 reward was not delivered");
    Require(!rsGetQuestCommand(player.get(), &command), "the level 85 reward was delivered twice");

    command.WParam = HAQUEST_CODE_ELEMENTARY_A;
    command.LParam = 1;
    Require(rsGetQuestCommand(player.get(), &command) && !rsGetQuestCommand(player.get(), &command),
        "a tutorial reward was delivered twice");
    command.LParam = 2;
    Require(rsGetQuestCommand(player.get(), &command), "the next step of a tutorial was refused");
    Require(rsQuestRewardIndex(HAQUEST_CODE_ELEMENTARY_A, 3) < 0 && rsQuestRewardIndex(0x7777, 1) < 0,
        "a command without a reward has a reward bit");
}

void TestItemTransfer()
{
    std::vector<BYTE> source(4000);
    for (std::size_t index = 0; index < source.size(); ++index) source[index] = static_cast<BYTE>(index % 7 + 1);
    std::vector<BYTE> packed(source.size() * 2);
    EecodeCompress(source.data(), packed.data(), static_cast<int>(source.size()));
    std::vector<BYTE> target(128 + 16, 0xEE);
    DecodeCompress(packed.data(), target.data(), 128);
    Require(std::equal(target.begin(), target.begin() + 128, source.begin()) &&
            std::all_of(target.begin() + 128, target.end(), [](BYTE value) { return value == 0xEE; }),
        "a compressed record wrote past its destination");

    auto trade = std::make_unique<sTRADE>();
    std::memset(trade.get(), 0, sizeof(sTRADE));
    trade->TradeItem[0].Flag = TRUE;
    trade->TradeItem[0].sItemInfo.CODE = 0x1234;
    trade->TradeItem[0].lpItem = reinterpret_cast<UiImageHandle>(static_cast<std::uintptr_t>(0x1000));
    trade->TradeItem[0].lpTempItem = reinterpret_cast<UiImageHandle>(static_cast<std::uintptr_t>(0x2000));
    auto packet = std::make_unique<TRANS_TRADEITEMS>();
    std::memset(packet.get(), 0, sizeof(TRANS_TRADEITEMS));
    EecodeCompress(reinterpret_cast<BYTE*>(trade.get()), packet->TradeBuff, sizeof(sTRADE));
    packet->size = sizeof(TRANS_TRADEITEMS);
    auto received = std::make_unique<sTRADE>();
    RecvTradeItems(packet.get(), received.get());
    Require(received->TradeItem[0].sItemInfo.CODE == 0x1234 && !received->TradeItem[0].lpItem &&
            !received->TradeItem[0].lpTempItem,
        "a traded item arrived with the other client's image addresses");
}

void TestPlayerAreaHits()
{
    auto target = Player();
    target->Position.x = 1000 * fONE;
    target->Position.y = 50 * fONE;
    target->Position.z = 2000 * fONE;
    const int radius = (40 + 60) * (40 + 60);
    Require(rsUserInAttackArea(1000 * fONE, 50 * fONE, 2000 * fONE, target.get(), radius) &&
            rsUserInAttackArea(1060 * fONE, 50 * fONE, 2080 * fONE, target.get(), radius),
        "a player inside an area attack was not hit");
    Require(!rsUserInAttackArea(1080 * fONE, 50 * fONE, 2080 * fONE, target.get(), radius),
        "a player outside an area attack was hit");
    Require(!rsUserInAttackArea(1000 * fONE, 200 * fONE, 2000 * fONE, target.get(), radius),
        "a player far above an area attack was hit");
}

void TestPacketSanitizer()
{
    std::vector<char> buffer(smSOCKBUFF_SIZE + 256, 'x');
    auto* login = reinterpret_cast<smTRANS_CHAR_COMMAND2*>(buffer.data());
    login->size = sizeof(smTRANS_CHAR_COMMAND2);
    login->code = smTRANSCODE_ID_GETUSERINFO;
    rsSanitizeClientPacket(login->code, buffer.data(), login->size, static_cast<DWORD>(buffer.size()));
    Require(std::strlen(login->szId) == sizeof(login->szId) - 1 && std::strlen(login->szName) == sizeof(login->szName) - 1,
        "an unterminated account name ran past its field");
    Require(std::all_of(buffer.begin() + sizeof(smTRANS_CHAR_COMMAND2), buffer.end(), [](char c) { return c == 0; }),
        "the bytes past a packet kept the previous packet's contents");

    std::fill(buffer.begin(), buffer.end(), 'y');
    auto* player = reinterpret_cast<smTRNAS_PLAYERINFO*>(buffer.data());
    rsSanitizeClientPacket(smTRANSCODE_PLAYERINFO, buffer.data(), sizeof(smTRNAS_PLAYERINFO), static_cast<DWORD>(buffer.size()));
    Require(std::strlen(player->smCharInfo.szName) < sizeof(player->smCharInfo.szName) &&
            std::strlen(player->smCharInfo.szModelName) < sizeof(player->smCharInfo.szModelName) &&
            std::strlen(player->smCharInfo.szModelName2) < sizeof(player->smCharInfo.szModelName2),
        "a player report's names ran past their fields");

    std::fill(buffer.begin(), buffer.end(), 'z');
    rsSanitizeClientPacket(smTRANSCODE_ITEMDOC, buffer.data(), 12, static_cast<DWORD>(buffer.size()));
    auto* message = reinterpret_cast<TRANS_CHATMESSAGE*>(buffer.data());
    Require(message->dwObjectSerial == 0 && message->szMessage[0] == 0, "a short packet's missing fields read old bytes");
}

void TestClientDebugLines()
{
    Saved<smCONFIG> savedClient(smConfig);
    Saved<rsSERVER_CONFIG> savedServer(rsServerConfig);
    Saved<ODBC_CONFIG> savedOdbc(Odbc_Config);
    Saved<TRANS_SERVER_LIST> savedList(TransServerList);

    const char* path = "debug-lines.ini";
    {
        std::ofstream ini(path, std::ios::binary);
        ini << "\xC6\xC4\xBE\xC6\xB6\xF5 \xBE\xCB\xB7\xBA\xBD\xBA*Bobby&\xC0\xCC\xBD\xBA\xB8\xB6\xBF\xA4~-\xA4\xCC\xA4\xBB /0\r\n"
               "\xBE\xCB\xB7\xBA\xBD\xBA*Bobby&\xC0\xCC\xBD\xBA\xB8\xB6\xBF\xA4~-\xA4\xCC\xA4\xBB "
               "\xBE\xCB\xB7\xBA\xBD\xBA*Bobby&\xC0\xCC\xBD\xBA\xB8\xB6\xBF\xA4~-\xA4\xCC\xA4\xBB ^^\r\n"
               "*\xC1\xF6\xC7\xFC\xBE\xD6\xB4\xCF field\\anim.ase\r\n";
    }
    smCONFIG* config = smConfigDecode(const_cast<char*>(path));
    std::filesystem::remove(path);
    Require(config->DebugMode == 0, "the client ini's hidden lines still turn debug mode on");
    Require(config->StageObjCnt == 1 && config->IsStageAniObject[0] == 1 &&
            std::strcmp(config->szFile_StageObject[0], "field\\anim.ase") == 0,
        "the line after the removed debug commands no longer reads");
}
}

int RunServerSessionTests()
{
    TestAdministration();
    TestClientDebugLines();
    TestPacketSanitizer();
    TestPlayerAreaHits();
    TestItemTransfer();
    TestQuestRewardsOnce();
    TestReconnect();
    TestLevelReports();
    TestSoulStoneWithoutMonster();
    TestServerRelay();
    TestPayments();
    TestCharacterReports();
    TestPartyJoins();
    TestSaturatedLife();
    TestExperienceGainCheck();
    TestFieldEntry();
    TestPlayerKillReports();
    std::cout << "Reconnects need the session key from the same address; level reports stay within the "
                 "experience the server knows; character reports name the loaded character; party joins "
                 "answer a request; kill reports name a connected killer; a soul stone without its monster is handed back; server relays open only as sealed; payments are charged from the fee table.\n";
    return 0;
}
