#include "platform/Types.h"
#include "network/transport/smwsock.h"
#include "platform/Platform.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
#include "core/AngleTables.h"
#include "app/config/NetType.h"
#include "app/config/GameConfig.h"
#include "assets/models/ModelMetadata.h"
#include "render/bridge/GameRenderDevice.h"
#include "compat/render/GameFilterEffect.h"
#include "game/world/StageObjects.h"
#include "render/scene/RenderMath.h"
#include "core/GameMath.h"
#include "render/scene/ProjectedGeometry.h"
#include "game/actors/character.h"
#include "app/config/fileread.h"
#include "game/world/field.h"
#include "Server/database/AccountRepository.h"
#include "Server/database/DatabaseQueue.h"
#include "Server/database/GameDatabase.h"
#include "Server/DllServer.h"
#include "Server/onserver.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <memory>
#include <mutex>
#include <numeric>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
using Priston::Database::Connection;
using Priston::Database::DatabaseQueue;
using Priston::Database::Parameters;
using Priston::Database::Result;
using Priston::Database::Transaction;
using Priston::Database::WorkClass;

std::unique_ptr<DatabaseQueue> databaseQueue;
std::mutex logoutMutex;
std::unordered_map<std::string, std::size_t> pendingLogouts;
std::atomic<std::uint64_t> itemLogSequence{0};

std::string Text(const char* value, std::size_t capacity)
{
    if (!value) return {};
    std::size_t length = 0;
    while (length < capacity && value[length]) ++length;
    return std::string(value, length);
}

std::string Number(std::int64_t value)
{
    return std::to_string(value);
}

std::string Canonical(std::string value)
{
    for (char& character : value)
        if (character >= 'A' && character <= 'Z') character += 'a' - 'A';
    return value;
}

std::int64_t Integer(const Result& result, std::size_t row, std::size_t column, std::int64_t fallback = 0)
{
    if (row >= result.rows.size() || column >= result.rows[row].size() || !result.rows[row][column]) return fallback;
    const auto& text = *result.rows[row][column];
    std::int64_t value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
        throw Priston::Database::Error("Database returned an invalid integer");
    return value;
}

std::string String(const Result& result, std::size_t row, std::size_t column)
{
    if (row >= result.rows.size() || column >= result.rows[row].size() || !result.rows[row][column]) return {};
    return *result.rows[row][column];
}

struct PlayerReference
{
    rsPLAYINFO* player = nullptr;
    DWORD connection = 0;
};

PlayerReference Reference(rsPLAYINFO* player)
{
    return {player, player ? player->dwConnectCount : 0};
}

rsPLAYINFO* Resolve(PlayerReference reference)
{
    if (!reference.player || !rsPlayInfo) return nullptr;
    for (int index = 0; index < CONNECTMAX; ++index)
        if (&rsPlayInfo[index] == reference.player)
            return rsPlayInfo[index].lpsmSock && rsPlayInfo[index].dwConnectCount == reference.connection
                ? &rsPlayInfo[index] : nullptr;
    return nullptr;
}

struct PlayerSnapshot
{
    PlayerReference reference;
    std::string account;
    std::string character;
    std::string ip;
    std::string product;
    std::string guid;
    int reservation = 0;
    int job = 0;
    int level = 0;
    DWORD clan = 0;
};

PlayerSnapshot Snapshot(rsPLAYINFO* player)
{
    PlayerSnapshot snapshot;
    if (!player) return snapshot;
    snapshot.reference = Reference(player);
    snapshot.account = Text(player->szID, sizeof(player->szID));
    snapshot.character = Text(player->szName, sizeof(player->szName));
    snapshot.product = Text(player->szGPCode, sizeof(player->szGPCode));
    snapshot.guid = Text(player->szGuid, sizeof(player->szGuid));
    snapshot.ip = player->lpsmSock ? Text(player->lpsmSock->szIPAddr, sizeof(player->lpsmSock->szIPAddr)) : std::string{};
    snapshot.reservation = player->Bl_RNo;
    snapshot.job = player->smCharInfo.JOB_CODE;
    snapshot.level = player->smCharInfo.Level;
    snapshot.clan = player->dwClanCode;
    return snapshot;
}

bool Submit(WorkClass category, std::string operation, DatabaseQueue::Work work,
            DatabaseQueue::Completion completion = {})
{
    return databaseQueue && databaseQueue->Submit(category, std::move(operation), std::move(work), std::move(completion));
}

std::int64_t Now()
{
    return static_cast<std::int64_t>(std::time(nullptr));
}

const char* RaceName(int job)
{
    return IsMorionJob(job) ? "Moryon" : "Tempskron";
}

int Occupation(int job)
{
    constexpr int values[] = {0, 2, 1, 4, 3, 7, 6, 5, 8, 9, 10, 11};
    return job >= 0 && job < static_cast<int>(std::size(values)) ? values[job] : 0;
}

void SendCommand(PlayerReference reference, int code, int w, int l, int s = 0, int e = 0)
{
    if (auto* player = Resolve(reference))
    {
        smTRANS_COMMAND command{};
        command.size = sizeof(command);
        command.code = code;
        command.WParam = w;
        command.LParam = l;
        command.SParam = s;
        command.EParam = e;
        player->lpsmSock->Send2(reinterpret_cast<char*>(&command), command.size, TRUE);
    }
}

Result FindReservation(Connection& connection, int reservation, const std::string& account = {})
{
    if (reservation > 0)
        return connection.Execute(
            "SELECT r.reservation_no, r.account_id, r.product_code, r.guid, r.duration_seconds, r.expires_at, COALESCE(p.product_type, -1) FROM billing_reservations r LEFT JOIN billing_products p ON p.product_code = r.product_code WHERE r.reservation_no = $1 AND r.consumed = 0",
            {Number(reservation)});
    return connection.Execute(
        "SELECT r.reservation_no, r.account_id, r.product_code, r.guid, r.duration_seconds, r.expires_at, COALESCE(p.product_type, -1) FROM billing_reservations r LEFT JOIN billing_products p ON p.product_code = r.product_code WHERE r.account_id = $1 AND r.consumed = 0 ORDER BY r.reservation_no LIMIT 1",
        {account});
}

void ApplyReservation(rsPLAYINFO& player, const Result& result)
{
    if (result.rows.empty()) return;
    player.Bl_RNo = static_cast<int>(Integer(result, 0, 0));
    const auto product = String(result, 0, 2);
    const auto guid = String(result, 0, 3);
    std::snprintf(player.szGPCode, sizeof(player.szGPCode), "%s", product.c_str());
    std::snprintf(player.szGuid, sizeof(player.szGuid), "%s", guid.c_str());
    player.UsePeriod = static_cast<int>(Integer(result, 0, 4));
    player.DisuseDay = static_cast<time_t>(Integer(result, 0, 5));
    player.GpType = static_cast<int>(Integer(result, 0, 6, -1));
    player.GpCode = player.GpType;
    player.dwPeriodTime = player.UsePeriod > 0 ? static_cast<DWORD>(Now() + player.UsePeriod) : 0;
}

void InsertCharacterEvent(Connection& connection, DWORD code, const std::string& ip,
                          const std::string& account, const std::string& character,
                          const std::string& product, int job, std::uint64_t experience,
                          DWORD level, DWORD money, const std::string& guid, int block)
{
    connection.Execute(
        "INSERT INTO character_events (event_code, account_id, character_name, ip, product_code, race_name, job_code, occupation, experience, level, money, guid, block_seconds, occurred_at) VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14)",
        {Number(code), account, character, ip, product, RaceName(job), Number(job), Number(Occupation(job)),
         std::to_string(experience), Number(level), Number(money), guid, Number(block), Number(Now())});
}

struct ItemLog
{
    int type = 0;
    std::string account;
    std::string character;
    std::uint32_t ip = 0;
    int flag = 0;
    std::string peerAccount;
    std::string peerCharacter;
    std::uint32_t peerIp = 0;
    int money = 0;
    int gift = 0;
    std::string telephone;
    std::vector<_LogITEM> items;
};

bool ParseItemLog(int type, int size, const void* data, ItemLog& output)
{
    if (!data || size <= 0 || size > static_cast<int>(sizeof(LogITEM_TRADE))) return false;
    output.type = type;
    if (type == 1)
    {
        constexpr auto header = sizeof(LogITEM) - sizeof(_LogITEM) * 32;
        if (size < static_cast<int>(header)) return false;
        LogITEM record{};
        std::memcpy(&record, data, static_cast<std::size_t>(size));
        if (record.size != size || record.ItemCount < 0 || record.ItemCount > 32 ||
            size != static_cast<int>(header + sizeof(_LogITEM) * record.ItemCount)) return false;
        output.account = Text(record.UserID, sizeof(record.UserID));
        output.character = Text(record.CharName, sizeof(record.CharName));
        output.ip = record.IP;
        output.flag = record.Flag;
        output.items.assign(record.Item, record.Item + record.ItemCount);
        return true;
    }
    if (type == 2)
    {
        constexpr auto header = sizeof(LogITEM_TRADE) - sizeof(_LogITEM) * 32;
        if (size < static_cast<int>(header)) return false;
        LogITEM_TRADE record{};
        std::memcpy(&record, data, static_cast<std::size_t>(size));
        if (record.size != size || record.ItemCount < 0 || record.ItemCount > 32 ||
            size != static_cast<int>(header + sizeof(_LogITEM) * record.ItemCount)) return false;
        output.account = Text(record.UserID, sizeof(record.UserID));
        output.character = Text(record.CharName, sizeof(record.CharName));
        output.ip = record.IP;
        output.flag = record.Flag;
        output.peerAccount = Text(record.TUserID, sizeof(record.TUserID));
        output.peerCharacter = Text(record.TCharName, sizeof(record.TCharName));
        output.peerIp = record.TIP;
        output.money = record.Money;
        output.items.assign(record.Item, record.Item + record.ItemCount);
        return true;
    }
    if (type == 3 && size == static_cast<int>(sizeof(LogGiftITEM)))
    {
        LogGiftITEM record{};
        std::memcpy(&record, data, sizeof(record));
        if (record.size != size) return false;
        output.account = Text(record.UserID, sizeof(record.UserID));
        output.character = Text(record.CharName, sizeof(record.CharName));
        output.ip = record.IP;
        output.flag = record.Flag;
        output.gift = record.GNo;
        output.telephone = Text(record.TEL, sizeof(record.TEL));
        output.items.push_back(record.Gitem);
        return true;
    }
    return false;
}
}

int UseDLL_Code = LOAD_DLL_SQL;
int UseDLL_Expined = FALSE;

void DispatchLogSqlCompletions()
{
    if (databaseQueue) databaseQueue->DispatchCompletions();
}

int InitLogSql()
{
    if (databaseQueue) return TRUE;
    auto connection = Priston::Database::OpenGameDatabase();
    Priston::Database::InitializeSchema(*connection);
    Priston::Database::InitializeServerSchema(*connection);
    const auto server = Text(rsServerConfig.szServerName, sizeof(rsServerConfig.szServerName));
    const auto now = Number(Now());
    {
        Priston::Database::Transaction transaction(*connection);
        // A killed process cannot run bSql_ServerExit. Reconcile sessions owned
        // by this server before accepting logins so accounts do not remain stuck.
        connection->Execute("UPDATE billing_sessions SET connected = 0, updated_at = $1 WHERE server_name = $2",
                            {now, server});
        connection->Execute("INSERT INTO server_lifecycle (server_name, state, occurred_at) VALUES ($1, $2, $3)",
                            {server, "started", now});
        transaction.Commit();
    }
    databaseQueue = std::make_unique<DatabaseQueue>(
        [] { return Priston::Database::OpenGameDatabase(); },
        DatabaseQueue::Limits{1023, LOG_ITEM_QUE_MAX, LOG_EVENT_QUE_MAX});
    UseDLL_Code = LOAD_DLL_SQL;
    UseDLL_Expined = FALSE;
    Server_SqlReady = TRUE;
    return TRUE;
}

int CloseLogSql()
{
    if (databaseQueue)
    {
        databaseQueue->Stop();
        databaseQueue->DispatchCompletions();
        databaseQueue.reset();
    }
    Server_SqlReady = FALSE;
    UseDLL_Code = LOAD_DLL_NONE;
    return TRUE;
}

int RecordLogSql(DWORD code, char* ip, char* account, char* character, char* product,
                 int, int job, std::uint64_t experience, DWORD level, DWORD money)
{
    const auto ipText = Text(ip, 45), id = Text(account, 32), name = Text(character, 32), gp = Text(product, 16);
    return Submit(WorkClass::Account, "character event", [=](Connection& connection) {
        InsertCharacterEvent(connection, code, ipText, id, name, gp, job, experience, level, money, {}, 0);
        return Result{};
    }) ? TRUE : FALSE;
}

int RecordGameLogSql(DWORD code, char* ip, char* account, char* character, char* product,
                     int job, char* guid, int block)
{
    const auto ipText = Text(ip, 45), id = Text(account, 32), name = Text(character, 32);
    const auto gp = Text(product, 16), guidText = Text(guid, 128);
    return Submit(WorkClass::Account, "game session event", [=](Connection& connection) {
        InsertCharacterEvent(connection, code, ipText, id, name, gp, job, 0, 0, 0, guidText, block);
        if (code == GAMELOG_SQL_LOGOUT)
            connection.Execute("UPDATE billing_sessions SET connected = 0, updated_at = $1 WHERE account_id = $2",
                               {Number(Now()), Canonical(id)});
        return Result{};
    }) ? TRUE : FALSE;
}

int bSql_Logout(char* account, char* character, char* ip, char* product, time_t disuseDay,
                int usePeriod, char* guid, int reservation)
{
    const auto id = Canonical(Text(account, 32));
    const auto name = Text(character, 32), ipText = Text(ip, 45), gp = Text(product, 16);
    const auto guidText = Text(guid, 128), server = Text(rsServerConfig.szServerName, sizeof(rsServerConfig.szServerName));
    {
        std::lock_guard lock(logoutMutex);
        ++pendingLogouts[id];
    }
    const bool queued = Submit(WorkClass::Account, "billing logout", [=](Connection& connection) {
        return connection.Execute(
            "INSERT INTO billing_sessions (account_id, character_name, ip, product_code, guid, reservation_no, disuse_at, use_period_seconds, connected, server_name, updated_at) VALUES ($1, $2, $3, $4, $5, $6, $7, $8, 0, $9, $10) ON CONFLICT (account_id) DO UPDATE SET character_name = $2, ip = $3, product_code = $4, guid = $5, reservation_no = $6, disuse_at = $7, use_period_seconds = $8, connected = 0, server_name = $9, updated_at = $10",
            {id, name, ipText, gp, guidText, Number(reservation), Number(disuseDay), Number(usePeriod), server, Number(Now())});
    }, [id](const Result*, const std::string&) {
        std::lock_guard lock(logoutMutex);
        const auto entry = pendingLogouts.find(id);
        if (entry != pendingLogouts.end() && --entry->second == 0) pendingLogouts.erase(entry);
    });
    if (!queued)
    {
        std::lock_guard lock(logoutMutex);
        const auto entry = pendingLogouts.find(id);
        if (entry != pendingLogouts.end() && --entry->second == 0) pendingLogouts.erase(entry);
    }
    return queued ? TRUE : FALSE;
}

int bSql_GetQueLogOut(char* account)
{
    std::lock_guard lock(logoutMutex);
    return pendingLogouts.find(Canonical(Text(account, 32))) != pendingLogouts.end() ? TRUE : FALSE;
}

int bSql_GetGPCode(char* product, char* productGroup)
{
    if (!product || !product[0]) return -1;
    auto connection = Priston::Database::OpenGameDatabase();
    const auto result = connection->Execute(
        "SELECT product_type FROM billing_products WHERE product_code = $1 AND enabled = 1", {Text(product, 16)});
    if (result.rows.empty()) return -1;
    const int type = static_cast<int>(Integer(result, 0, 0, -1));
    if (productGroup) std::snprintf(productGroup, 16, "%d", type);
    return type;
}

int bSql_PCUse(rsPLAYINFO* player)
{
    const auto snapshot = Snapshot(player);
    if (!player || snapshot.reservation <= 0) return FALSE;
    return Submit(WorkClass::Account, "billing usage", [snapshot](Connection& connection) {
        connection.Execute("UPDATE billing_sessions SET updated_at = $1 WHERE account_id = $2 AND reservation_no = $3",
                           {Number(Now()), Canonical(snapshot.account), Number(snapshot.reservation)});
        return FindReservation(connection, snapshot.reservation);
    }, [reference = snapshot.reference](const Result* result, const std::string&) {
        if (!result || result->rows.empty()) return;
        if (auto* current = Resolve(reference))
        {
            const auto expires = Integer(*result, 0, 5);
            const auto duration = Integer(*result, 0, 4);
            if (expires > 0) current->DisuseDay = static_cast<time_t>(expires);
            else if (duration > 0) current->dwPeriodTime = static_cast<DWORD>(Now() + duration);
        }
    }) ? TRUE : FALSE;
}

int bUrs_Expined(rsPLAYINFO* player)
{
    const auto snapshot = Snapshot(player);
    if (!player) return FALSE;
    return Submit(WorkClass::Account, "account expiry", [snapshot](Connection& connection) {
        return connection.Execute("SELECT disuse_at FROM billing_sessions WHERE account_id = $1",
                                  {Canonical(snapshot.account)});
    }, [reference = snapshot.reference](const Result* result, const std::string&) {
        if (!result || result->rows.empty()) return;
        if (auto* current = Resolve(reference))
        {
            const auto expiry = Integer(*result, 0, 0);
            current->dwPeriodTime = expiry > Now() ? static_cast<DWORD>(expiry) : 0;
        }
    }) ? TRUE : FALSE;
}

int bSql_PCSearchReserv(rsPLAYINFO* player)
{
    const auto snapshot = Snapshot(player);
    if (!player) return FALSE;
    return Submit(WorkClass::Account, "billing reservation search", [snapshot](Connection& connection) {
        return FindReservation(connection, snapshot.reservation, Canonical(snapshot.account));
    }, [reference = snapshot.reference](const Result* result, const std::string&) {
        if (!result || result->rows.empty()) return;
        if (auto* current = Resolve(reference))
        {
            ApplyReservation(*current, *result);
            if (current->Bl_RNo > 0) bSql_PCRNoReservProduct(current);
            else srDisplayBillingTime(current, 0);
        }
    }) ? TRUE : FALSE;
}

int bSql_ChangeUserIdGpCodeGame(int reservation)
{
    if (reservation <= 0) return FALSE;
    return Submit(WorkClass::Account, "billing reservation change", [reservation](Connection& connection) {
        return FindReservation(connection, reservation);
    }, [](const Result* result, const std::string&) {
        if (!result || result->rows.empty()) return;
        const auto account = Canonical(String(*result, 0, 1));
        for (int index = 0; rsPlayInfo && index < CONNECTMAX; ++index)
            if (rsPlayInfo[index].lpsmSock && Canonical(Text(rsPlayInfo[index].szID, sizeof(rsPlayInfo[index].szID))) == account)
            {
                ApplyReservation(rsPlayInfo[index], *result);
                srDisplayBillingTime(&rsPlayInfo[index], 0);
                break;
            }
    }) ? TRUE : FALSE;
}

int bSql_PCRNoReservProduct(rsPLAYINFO* player)
{
    const auto snapshot = Snapshot(player);
    if (!player || snapshot.reservation <= 0) return FALSE;
    return Submit(WorkClass::Account, "billing remaining time", [snapshot](Connection& connection) {
        return FindReservation(connection, snapshot.reservation);
    }, [reference = snapshot.reference](const Result* result, const std::string&) {
        if (!result || result->rows.empty()) return;
        if (auto* current = Resolve(reference))
        {
            const auto expiry = Integer(*result, 0, 5);
            const auto remaining = expiry > 0 ? std::max<std::int64_t>(0, expiry - Now()) : Integer(*result, 0, 4);
            srDisplayBillingTime(current, static_cast<int>(remaining));
        }
    }) ? TRUE : FALSE;
}

int bSql_EventLogon(rsPLAYINFO* player)
{
    const auto snapshot = Snapshot(player);
    if (!player) return FALSE;
    return Submit(WorkClass::Event, "event login", [snapshot](Connection& connection) {
        connection.Execute("INSERT INTO event_entries (account_id, character_name, event_code, occurred_at) VALUES ($1, $2, $3, $4) ON CONFLICT (account_id, character_name, event_code) DO NOTHING",
                           {Canonical(snapshot.account), snapshot.character, Number(BILLING_SQL_EVENT_LOGIN), Number(Now())});
        return FindReservation(connection, snapshot.reservation, Canonical(snapshot.account));
    }, [reference = snapshot.reference](const Result* result, const std::string&) {
        if (auto* current = Resolve(reference))
        {
            if (result && !result->rows.empty()) ApplyReservation(*current, *result);
            rsEventLogOn_Sucess(current);
        }
    }) ? TRUE : FALSE;
}

int bSql_EventLogOut(rsPLAYINFO* player)
{
    const auto snapshot = Snapshot(player);
    if (!player) return FALSE;
    return Submit(WorkClass::Event, "event logout", [snapshot](Connection& connection) {
        connection.Execute("INSERT INTO event_entries (account_id, character_name, event_code, occurred_at) VALUES ($1, $2, $3, $4) ON CONFLICT (account_id, character_name, event_code) DO UPDATE SET occurred_at = $4",
                           {Canonical(snapshot.account), snapshot.character, Number(BILLING_SQL_EVENT_LOGOUT), Number(Now())});
        return connection.Execute("UPDATE billing_sessions SET connected = 0, updated_at = $1 WHERE account_id = $2",
                                  {Number(Now()), Canonical(snapshot.account)});
    }) ? TRUE : FALSE;
}

int bSql_GetExpGameTime(rsPLAYINFO* player, int gamePlayTime)
{
    const auto reference = Reference(player);
    const auto account = player ? Text(player->szUserExpTimeID, sizeof(player->szUserExpTimeID)) : std::string{};
    const auto character = player ? Text(player->szUserExpTimeName, sizeof(player->szUserExpTimeName)) : std::string{};
    if (!player || gamePlayTime < 0) return FALSE;
    return Submit(WorkClass::Account, "experience time", [=](Connection& connection) {
        if (gamePlayTime > 0)
            connection.Execute("INSERT INTO experience_time (account_id, character_name, played_seconds) VALUES ($1, $2, $3) ON CONFLICT (account_id, character_name) DO UPDATE SET played_seconds = $3",
                               {Canonical(account), character, Number(gamePlayTime)});
        return connection.Execute("SELECT played_seconds FROM experience_time WHERE account_id = $1 AND character_name = $2",
                                  {Canonical(account), character});
    }, [reference, gamePlayTime](const Result* result, const std::string&) {
        if (gamePlayTime != 0 || !result) return;
        if (auto* current = Resolve(reference))
        {
            current->dwExpGameTimeCheck = dwPlayServTime;
            current->dwExpGameTime = static_cast<DWORD>(Integer(*result, 0, 0) * 1000);
        }
    }) ? TRUE : FALSE;
}

int bClan_GetTicket()
{
    return Priston::Database::CreateClanTicket();
}

int bClan_UserTicket(rsPLAYINFO* player, int remove)
{
    const auto snapshot = Snapshot(player);
    const int ticket = player ? player->ClanTicketCode : 0;
    if (!player || ticket <= 0) return FALSE;
    return Submit(WorkClass::Event, "clan ticket", [=](Connection& connection) {
        if (remove)
            return connection.Execute("DELETE FROM clan_tickets WHERE account_id = $1", {Canonical(snapshot.account)});
        return connection.Execute("INSERT INTO clan_tickets (account_id, character_name, ip, ticket_no, job_code, level, issued_at) VALUES ($1, $2, $3, $4, $5, $6, $7) ON CONFLICT (account_id) DO UPDATE SET character_name = $2, ip = $3, ticket_no = $4, job_code = $5, level = $6, issued_at = $7",
                                  {Canonical(snapshot.account), snapshot.character, snapshot.ip, Number(ticket), Number(snapshot.job), Number(snapshot.level), Number(Now())});
    }) ? TRUE : FALSE;
}

int bClan_InsertPoint(rsPLAYINFO* player, int points)
{
    const auto snapshot = Snapshot(player);
    if (!player) return FALSE;
    return Submit(WorkClass::Event, "clan points", [=](Connection& connection) {
        return connection.Execute("INSERT INTO clan_members (account_id, character_name, clan_mark, points) VALUES ($1, $2, $3, $4) ON CONFLICT (account_id, character_name) DO UPDATE SET points = clan_members.points + $4, clan_mark = $3",
                                  {Canonical(snapshot.account), snapshot.character, Number(snapshot.clan), Number(points)});
    }) ? TRUE : FALSE;
}

int bClan_GetClanMarkCode(rsPLAYINFO* player)
{
    const auto snapshot = Snapshot(player);
    if (!player) return FALSE;
    player->dwCheck_MasterClanTime = dwPlayServTime;
    return Submit(WorkClass::Event, "clan mark", [snapshot](Connection& connection) {
        return connection.Execute("SELECT clan_mark FROM clan_members WHERE account_id = $1 AND character_name = $2",
                                  {Canonical(snapshot.account), snapshot.character});
    }, [reference = snapshot.reference](const Result* result, const std::string&) {
        if (auto* current = Resolve(reference))
            current->CallBack_ClanMarkNum(result && !result->rows.empty() ? static_cast<int>(Integer(*result, 0, 0)) : -1);
    }) ? TRUE : FALSE;
}

int bSql_SODRecord(rsPLAYINFO* player, int level, int score, int kills, int totalScore,
                   int successfulUsers, int totalUsers, int sodCode)
{
    const auto snapshot = Snapshot(player);
    if (!player) return FALSE;
    return Submit(WorkClass::Event, "sod result", [=](Connection& connection) {
        return connection.Execute("INSERT INTO sod_events (account_id, character_name, product_code, ip, job_code, score, kills, level, total_score, total_users, successful_users, reservation_no, sod_code, occurred_at) VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14)",
            {Canonical(snapshot.account), snapshot.character, snapshot.product, snapshot.ip, Number(snapshot.job), Number(score), Number(kills), Number(level), Number(totalScore), Number(totalUsers), Number(successfulUsers), Number(snapshot.reservation), Number(sodCode), Number(Now())});
    }) ? TRUE : FALSE;
}

int bSql_StarPoint(rsPLAYINFO* player, int points, int source)
{
    const auto snapshot = Snapshot(player);
    if (!player || points < 0) return FALSE;
    return Submit(WorkClass::Event, "star points", [=](Connection& connection) {
        Transaction transaction(connection);
        connection.Execute("INSERT INTO star_points (account_id, balance) VALUES ($1, 0) ON CONFLICT (account_id) DO NOTHING",
                           {Canonical(snapshot.account)});
        if (points > 0)
        {
            connection.Execute("UPDATE star_points SET balance = balance + $1 WHERE account_id = $2",
                               {Number(points), Canonical(snapshot.account)});
            connection.Execute("INSERT INTO star_point_events (account_id, character_name, points, source, job_code, level, occurred_at) VALUES ($1, $2, $3, $4, $5, $6, $7)",
                               {Canonical(snapshot.account), snapshot.character, Number(points), Number(source), Number(snapshot.job), Number(snapshot.level), Number(Now())});
        }
        auto result = connection.Execute("SELECT balance FROM star_points WHERE account_id = $1", {Canonical(snapshot.account)});
        transaction.Commit();
        return result;
    }, [reference = snapshot.reference](const Result* result, const std::string&) {
        if (result && !result->rows.empty())
            SendCommand(reference, smTRANSCODE_STARPOINT, static_cast<int>(std::clamp<long long>(Integer(*result, 0, 0), INT_MIN, INT_MAX)), 0);
    }) ? TRUE : FALSE;
}

int bSql_GiveMoney(rsPLAYINFO* player, int money)
{
    const auto snapshot = Snapshot(player);
    if (!player || money <= 0) return FALSE;
    return Submit(WorkClass::Event, "money contribution", [=](Connection& connection) {
        return connection.Execute("INSERT INTO contribution_events (account_id, character_name, amount, occurred_at) VALUES ($1, $2, $3, $4)",
                                  {Canonical(snapshot.account), snapshot.character, Number(money), Number(Now())});
    }) ? TRUE : FALSE;
}

int bSql_ClanMoney(rsPLAYINFO* player, int cash, int cashFlag, int kind)
{
    const auto snapshot = Snapshot(player);
    if (!player || cash < 0 || cashFlag < 0 || cashFlag > 2 || snapshot.clan == 0) return FALSE;
    return Submit(WorkClass::Event, "clan fund", [=](Connection& connection) {
        Transaction transaction(connection);
        connection.Execute("INSERT INTO clan_funds (kind, clan_code, balance) VALUES ($1, $2, 0) ON CONFLICT (kind, clan_code) DO NOTHING",
                           {Number(kind), Number(snapshot.clan)});
        if (cashFlag == 1 && cash > 0)
        {
            const auto changed = connection.Execute("UPDATE clan_funds SET balance = balance - $1 WHERE kind = $2 AND clan_code = $3 AND balance >= $1",
                                                    {Number(cash), Number(kind), Number(snapshot.clan)});
            if (changed.affectedRows != 1) throw Priston::Database::Error("Clan fund has insufficient balance");
        }
        else if (cashFlag == 2 && cash > 0)
            connection.Execute("UPDATE clan_funds SET balance = balance + $1 WHERE kind = $2 AND clan_code = $3",
                               {Number(cash), Number(kind), Number(snapshot.clan)});
        auto result = connection.Execute("SELECT balance FROM clan_funds WHERE kind = $1 AND clan_code = $2",
                                         {Number(kind), Number(snapshot.clan)});
        const auto amount = cashFlag == 1 ? -cash : cashFlag == 2 ? cash : 0;
        if (cashFlag != 0)
            connection.Execute("INSERT INTO clan_fund_events (kind, clan_code, account_id, character_name, amount, balance, occurred_at) VALUES ($1, $2, $3, $4, $5, $6, $7)",
                               {Number(kind), Number(snapshot.clan), Canonical(snapshot.account), snapshot.character, Number(amount), Number(Integer(result, 0, 0)), Number(Now())});
        transaction.Commit();
        return result;
    }, [reference = snapshot.reference, cash, cashFlag, kind](const Result* result, const std::string&) {
        if (!result || result->rows.empty()) return;
        if (auto* current = Resolve(reference))
        {
            const int balance = static_cast<int>(std::clamp<long long>(Integer(*result, 0, 0), INT_MIN, INT_MAX));
            int delta = 0;
            if (cashFlag == 1) { current->AddServerMoney(cash, WHERE_CLAN_MONEY); delta = cash; }
            if (cashFlag == 2) { current->SubServerMoney(cash, WHERE_CLAN_MONEY); delta = -cash; }
            if (cashFlag != 0) rsClanMoneyLog(current, delta, balance);
            SendCommand(reference, smTRANSCODE_CLANMONEY, balance, delta, kind);
        }
    }) ? TRUE : FALSE;
}

int bSql_PollRecord(rsPLAYINFO* player, int pollKind, int pollCount, BYTE* pollData)
{
    const auto snapshot = Snapshot(player);
    if (!player || pollCount < 0 || pollCount > 10 || (pollCount > 0 && !pollData)) return FALSE;
    std::array<int, 10> answers{};
    for (int index = 0; index < pollCount; ++index) answers[index] = pollData[index];
    return Submit(WorkClass::Event, "poll response", [=](Connection& connection) {
        if (pollCount == 0)
            return connection.Execute("SELECT 1 FROM poll_responses WHERE account_id = $1 AND poll_code = $2",
                                      {Canonical(snapshot.account), Number(pollKind)});
        return connection.Execute("INSERT INTO poll_responses (account_id, character_name, poll_code, answer_count, answer_0, answer_1, answer_2, answer_3, answer_4, answer_5, answer_6, answer_7, answer_8, answer_9, occurred_at) VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14, $15) ON CONFLICT (account_id, poll_code) DO NOTHING",
            {Canonical(snapshot.account), snapshot.character, Number(pollKind), Number(pollCount), Number(answers[0]), Number(answers[1]), Number(answers[2]), Number(answers[3]), Number(answers[4]), Number(answers[5]), Number(answers[6]), Number(answers[7]), Number(answers[8]), Number(answers[9]), Number(Now())});
    }, [reference = snapshot.reference, pollKind, pollCount](const Result* result, const std::string&) {
        if (pollCount == 0 && result)
            SendCommand(reference, smTRANSCODE_PUBLIC_POLLING, pollKind, result->rows.empty() ? 1 : 0);
    }) ? TRUE : FALSE;
}

int bSql_EventJoin(rsPLAYINFO* player)
{
    const auto snapshot = Snapshot(player);
    if (!player) return FALSE;
    return Submit(WorkClass::Event, "event registration", [=](Connection& connection) {
        return connection.Execute("INSERT INTO event_entries (account_id, character_name, event_code, occurred_at) VALUES ($1, $2, $3, $4) ON CONFLICT (account_id, character_name, event_code) DO NOTHING",
                                  {Canonical(snapshot.account), snapshot.character, Number(GAMELOG_SQL_EVENTJOIN), Number(Now())});
    }) ? TRUE : FALSE;
}

int bSql_RecordCurrency()
{
    const rsCURRENCY_LOG snapshot = CurrencyLog;
    const int tax = rsBlessCastle.Tax;
    const DWORD masterClan = rsBlessCastle.dwMasterClan;
    const auto taxed = [tax](std::int64_t value) { return value + value * tax / 100; };
    const std::array<std::int64_t, 9> values = {
        taxed(snapshot.int64_CraftMoney), taxed(snapshot.int64_AgingMoney), taxed(snapshot.int64_ShopMoney),
        taxed(snapshot.int64_ShopPotionMoney[0]), taxed(snapshot.int64_ShopPotionMoney[1]), taxed(snapshot.int64_ShopPotionMoney[2]),
        snapshot.int64_ForceOrbMoney, snapshot.int64_WarpgateMoney, snapshot.int64_LearnSkillMoney};
    const auto total = std::accumulate(values.begin(), values.end(), std::int64_t{0});
    if (total == 0) return TRUE;
    return Submit(WorkClass::Event, "currency snapshot", [=](Connection& connection) {
        return connection.Execute("INSERT INTO currency_events (master_clan, craft, aging, shop, potion_0, potion_1, potion_2, force_orb, warp, skill, total, tax, occurred_at) VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13)",
            {Number(masterClan), Number(values[0]), Number(values[1]), Number(values[2]), Number(values[3]), Number(values[4]), Number(values[5]), Number(values[6]), Number(values[7]), Number(values[8]), Number(total), Number(tax), Number(Now())});
    }, [snapshot](const Result* result, const std::string&) {
        if (!result) return;
        CurrencyLog.int64_CraftMoney -= snapshot.int64_CraftMoney;
        CurrencyLog.int64_AgingMoney -= snapshot.int64_AgingMoney;
        CurrencyLog.int64_ShopMoney -= snapshot.int64_ShopMoney;
        for (int index = 0; index < 3; ++index) CurrencyLog.int64_ShopPotionMoney[index] -= snapshot.int64_ShopPotionMoney[index];
        CurrencyLog.int64_ForceOrbMoney -= snapshot.int64_ForceOrbMoney;
        CurrencyLog.int64_WarpgateMoney -= snapshot.int64_WarpgateMoney;
        CurrencyLog.int64_LearnSkillMoney -= snapshot.int64_LearnSkillMoney;
    }) ? TRUE : FALSE;
}

int b_IPRecord(char* serverName, JUNGIP* addresses)
{
    if (!addresses || addresses->IPCount < 0 || addresses->IPCount > JUNGIP_MAX) return FALSE;
    const auto server = Text(serverName, 64);
    const std::vector<DWORD> values(addresses->IP, addresses->IP + addresses->IPCount);
    return Submit(WorkClass::Account, "pcbang addresses", [server, values](Connection& connection) {
        Transaction transaction(connection);
        for (const auto value : values)
            connection.Execute("INSERT INTO pcbang_usage (server_name, measured_seconds, ip_value, occurred_at) VALUES ($1, 0, $2, $3)",
                               {server, Number(value), Number(Now())});
        transaction.Commit();
        return Result{};
    }) ? TRUE : FALSE;
}

int b_IPRecordTime(char* serverName, JUNGIP* addresses)
{
    if (!addresses || addresses->IPCount < 0 || addresses->IPCount > JUNGIP_MAX) return FALSE;
    const auto server = Text(serverName, 64);
    const std::vector<DWORD> values(addresses->IP, addresses->IP + addresses->IPCount);
    return Submit(WorkClass::Account, "pcbang duration", [server, values](Connection& connection) {
        Transaction transaction(connection);
        for (const auto value : values)
            connection.Execute("INSERT INTO pcbang_usage (server_name, measured_seconds, ip_value, occurred_at) VALUES ($1, 120, $2, $3)",
                               {server, Number(value), Number(Now())});
        transaction.Commit();
        return Result{};
    }) ? TRUE : FALSE;
}

int b_PushLogItemQue(int type, int size, void* data)
{
    ItemLog log;
    if (!ParseItemLog(type, size, data, log)) return FALSE;
    const auto token = Number(Now()) + "-" + Number(static_cast<std::int64_t>(itemLogSequence.fetch_add(1)));
    return Submit(WorkClass::Item, "item audit", [log = std::move(log), token](Connection& connection) {
        Transaction transaction(connection);
        connection.Execute("INSERT INTO item_log_headers (log_token, log_type, account_id, character_name, ip_value, flag, peer_account_id, peer_character_name, peer_ip_value, money, gift_no, telephone, item_count, occurred_at) VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14)",
            {token, Number(log.type), log.account, log.character, Number(log.ip), Number(log.flag), log.peerAccount, log.peerCharacter, Number(log.peerIp), Number(log.money), Number(log.gift), log.telephone, Number(log.items.size()), Number(Now())});
        for (std::size_t index = 0; index < log.items.size(); ++index)
            connection.Execute("INSERT INTO item_log_entries (log_token, item_index, item_code, item_head, item_checksum) VALUES ($1, $2, $3, $4, $5)",
                               {token, Number(index), Number(log.items[index].dwCode), Number(log.items[index].dwINo[0]), Number(log.items[index].dwINo[1])});
        transaction.Commit();
        return Result{};
    }) ? TRUE : FALSE;
}

int bSql_ServerDown()
{
    const auto server = Text(rsServerConfig.szServerName, sizeof(rsServerConfig.szServerName));
    return Submit(WorkClass::Account, "server down", [server](Connection& connection) {
        return connection.Execute("INSERT INTO server_lifecycle (server_name, state, occurred_at) VALUES ($1, $2, $3)",
                                  {server, "down", Number(Now())});
    }) ? TRUE : FALSE;
}

int bSql_ServerExit()
{
    const auto server = Text(rsServerConfig.szServerName, sizeof(rsServerConfig.szServerName));
    return Submit(WorkClass::Account, "server exit", [server](Connection& connection) {
        Transaction transaction(connection);
        connection.Execute("UPDATE billing_sessions SET connected = 0, updated_at = $1 WHERE server_name = $2",
                           {Number(Now()), server});
        auto result = connection.Execute("INSERT INTO server_lifecycle (server_name, state, occurred_at) VALUES ($1, $2, $3)",
                                         {server, "stopped", Number(Now())});
        transaction.Commit();
        return result;
    }) ? TRUE : FALSE;
}

int b_SqlGetQueSize()
{
    return databaseQueue ? static_cast<int>(databaseQueue->Statistics(WorkClass::Account).pending) : 0;
}

int b_SqlGetLossCount()
{
    return databaseQueue ? static_cast<int>(databaseQueue->Statistics(WorkClass::Account).rejected) : 0;
}

int b_SqlGetItemQueSize()
{
    return databaseQueue ? static_cast<int>(databaseQueue->Statistics(WorkClass::Item).pending) : 0;
}

int b_SqlGetItemLossCount()
{
    return databaseQueue ? static_cast<int>(databaseQueue->Statistics(WorkClass::Item).rejected) : 0;
}

int b_SqlGetEventQueSize()
{
    return databaseQueue ? static_cast<int>(databaseQueue->Statistics(WorkClass::Event).pending) : 0;
}

int b_SqlGetEventLossCount()
{
    return databaseQueue ? static_cast<int>(databaseQueue->Statistics(WorkClass::Event).rejected) : 0;
}

int b_SqlGetQueProcessTime(DWORD* maximum, DWORD* average)
{
    if (!maximum || !average || !databaseQueue) return FALSE;
    const auto stats = databaseQueue->Statistics(WorkClass::Account);
    *maximum = static_cast<DWORD>(std::min<std::uint64_t>(stats.maxMicroseconds / 1000, UINT32_MAX));
    *average = stats.completed ? static_cast<DWORD>(std::min<std::uint64_t>(stats.totalMicroseconds / stats.completed / 1000, UINT32_MAX)) : 0;
    return static_cast<int>(stats.completed);
}
