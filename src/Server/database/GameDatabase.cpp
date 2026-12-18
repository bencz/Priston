#include "Server/database/GameDatabase.h"
#include "Server/database/AccountRepository.h"
#include "platform/Crypto.h"
#include <array>
#include <charconv>
#include <ctime>
#include <mutex>

namespace Priston::Database
{
namespace
{
constexpr unsigned PasswordIterations = 600000;
const std::string PasswordPrefix = "pt-pbkdf2-sha256$";
template<std::size_t N> std::string Hex(const std::array<std::uint8_t, N>& bytes)
{
    constexpr char digits[] = "0123456789abcdef";
    std::string result;
    result.reserve(2 * N);
    for (auto byte : bytes) { result += digits[byte >> 4]; result += digits[byte & 15]; }
    return result;
}
template<std::size_t N> bool Unhex(const std::string& text, std::array<std::uint8_t, N>& bytes)
{
    if (text.size() != 2 * N) return false;
    auto digit = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return -1;
    };
    for (std::size_t i = 0; i < N; ++i)
    {
        const auto hi = digit(text[2 * i]), lo = digit(text[2 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        bytes[i] = static_cast<std::uint8_t>((hi << 4) | lo);
    }
    return true;
}
bool VerifyPassword(const std::string& password, const std::string& encoded)
{
    if (encoded.compare(0, PasswordPrefix.size(), PasswordPrefix) != 0) return false;
    const auto iterationEnd = encoded.find('$', PasswordPrefix.size());
    if (iterationEnd == std::string::npos) return false;
    const auto saltEnd = encoded.find('$', iterationEnd + 1);
    if (saltEnd == std::string::npos) return false;
    unsigned iterations = 0;
    const auto parsed = std::from_chars(encoded.data() + PasswordPrefix.size(), encoded.data() + iterationEnd, iterations);
    if (parsed.ec != std::errc{} || parsed.ptr != encoded.data() + iterationEnd ||
        iterations < 100000 || iterations > 2000000) return false;
    std::array<std::uint8_t, 16> salt{};
    std::array<std::uint8_t, 32> stored{}, derived{};
    if (!Unhex(encoded.substr(iterationEnd + 1, saltEnd - iterationEnd - 1), salt) ||
        !Unhex(encoded.substr(saltEnd + 1), stored)) return false;
    Platform::DerivePasswordKey(password, salt.data(), salt.size(), iterations, derived.data(), derived.size());
    volatile unsigned difference = 0;
    for (std::size_t i = 0; i < stored.size(); ++i) difference = difference | (stored[i] ^ derived[i]);
    return difference == 0;
}
// An unknown ID is checked against a hash no password matches, so its answer takes as long as a wrong password's.
const std::string& UnknownAccountHash()
{
    static const std::string hash = [] {
        std::array<std::uint8_t, 16> salt{};
        std::array<std::uint8_t, 32> derived{};
        Platform::RandomBytes(salt.data(), salt.size());
        Platform::RandomBytes(derived.data(), derived.size());
        return PasswordPrefix + std::to_string(PasswordIterations) + "$" + Hex(salt) + "$" + Hex(derived);
    }();
    return hash;
}
std::mutex locationMutex;
std::string configuredLocation;
}
void SetGameDatabaseLocation(const std::string& location)
{
    std::lock_guard<std::mutex> lock(locationMutex);
    configuredLocation = location;
}
std::unique_ptr<Connection> OpenGameDatabase()
{
    std::string location;
    {
        std::lock_guard<std::mutex> lock(locationMutex);
        location = configuredLocation;
    }
    if (location.empty() && std::string(BackendName()) == "sqlite") location = "priston.sqlite3";
    return Open(location);
}
void InitializeGameDatabase()
{
    auto database = OpenGameDatabase();
    InitializeSchema(*database);
    InitializeServerSchema(*database);
}

void InitializeServerSchema(Connection& connection)
{
    Transaction transaction(connection);
    // Decimal text preserves all uint64 values on both SQLite and PostgreSQL.
    constexpr const char* characterEventsSchema = "CREATE TABLE IF NOT EXISTS character_events (event_code INTEGER NOT NULL, account_id VARCHAR(32) NOT NULL, character_name VARCHAR(32) NOT NULL, ip VARCHAR(45) NOT NULL, product_code VARCHAR(16) NOT NULL, race_name VARCHAR(16) NOT NULL, job_code INTEGER NOT NULL, occupation INTEGER NOT NULL, experience TEXT NOT NULL, level INTEGER NOT NULL, money BIGINT NOT NULL, guid VARCHAR(128) NOT NULL, block_seconds INTEGER NOT NULL, occurred_at BIGINT NOT NULL)";
    connection.Execute(characterEventsSchema);
    connection.Execute("CREATE TABLE IF NOT EXISTS billing_products (product_code VARCHAR(16) PRIMARY KEY, product_type INTEGER NOT NULL, duration_seconds BIGINT NOT NULL DEFAULT 0, expires_at BIGINT NOT NULL DEFAULT 0, enabled INTEGER NOT NULL DEFAULT 1 CHECK (enabled IN (0, 1)))");
    connection.Execute("CREATE TABLE IF NOT EXISTS billing_reservations (reservation_no INTEGER PRIMARY KEY, account_id VARCHAR(32) NOT NULL, product_code VARCHAR(16) NOT NULL, guid VARCHAR(128) NOT NULL, duration_seconds BIGINT NOT NULL DEFAULT 0, expires_at BIGINT NOT NULL DEFAULT 0, consumed INTEGER NOT NULL DEFAULT 0 CHECK (consumed IN (0, 1)))");
    connection.Execute("CREATE TABLE IF NOT EXISTS billing_sessions (account_id VARCHAR(32) PRIMARY KEY, character_name VARCHAR(32) NOT NULL, ip VARCHAR(45) NOT NULL, product_code VARCHAR(16) NOT NULL, guid VARCHAR(128) NOT NULL, reservation_no INTEGER NOT NULL DEFAULT 0, disuse_at BIGINT NOT NULL DEFAULT 0, use_period_seconds BIGINT NOT NULL DEFAULT 0, connected INTEGER NOT NULL DEFAULT 0 CHECK (connected IN (0, 1)), server_name VARCHAR(64) NOT NULL, updated_at BIGINT NOT NULL)");
    connection.Execute("CREATE TABLE IF NOT EXISTS experience_time (account_id VARCHAR(32) NOT NULL, character_name VARCHAR(32) NOT NULL, played_seconds BIGINT NOT NULL DEFAULT 0, PRIMARY KEY (account_id, character_name))");
    connection.Execute("CREATE TABLE IF NOT EXISTS clan_tickets (account_id VARCHAR(32) PRIMARY KEY, character_name VARCHAR(32) NOT NULL, ip VARCHAR(45) NOT NULL, ticket_no INTEGER NOT NULL, job_code INTEGER NOT NULL, level INTEGER NOT NULL, issued_at BIGINT NOT NULL)");
    connection.Execute("CREATE TABLE IF NOT EXISTS clan_members (account_id VARCHAR(32) NOT NULL, character_name VARCHAR(32) NOT NULL, clan_mark BIGINT NOT NULL DEFAULT 0, points BIGINT NOT NULL DEFAULT 0, PRIMARY KEY (account_id, character_name))");
    connection.Execute("CREATE TABLE IF NOT EXISTS star_points (account_id VARCHAR(32) PRIMARY KEY, balance BIGINT NOT NULL DEFAULT 0 CHECK (balance >= 0))");
    connection.Execute("CREATE TABLE IF NOT EXISTS star_point_events (account_id VARCHAR(32) NOT NULL, character_name VARCHAR(32) NOT NULL, points INTEGER NOT NULL, source INTEGER NOT NULL, job_code INTEGER NOT NULL, level INTEGER NOT NULL, occurred_at BIGINT NOT NULL)");
    connection.Execute("CREATE TABLE IF NOT EXISTS clan_funds (kind INTEGER NOT NULL, clan_code BIGINT NOT NULL, balance BIGINT NOT NULL DEFAULT 0 CHECK (balance >= 0), PRIMARY KEY (kind, clan_code))");
    connection.Execute("CREATE TABLE IF NOT EXISTS clan_fund_events (kind INTEGER NOT NULL, clan_code BIGINT NOT NULL, account_id VARCHAR(32) NOT NULL, character_name VARCHAR(32) NOT NULL, amount BIGINT NOT NULL, balance BIGINT NOT NULL, occurred_at BIGINT NOT NULL)");
    connection.Execute("CREATE TABLE IF NOT EXISTS contribution_events (account_id VARCHAR(32) NOT NULL, character_name VARCHAR(32) NOT NULL, amount BIGINT NOT NULL, occurred_at BIGINT NOT NULL)");
    connection.Execute("CREATE TABLE IF NOT EXISTS sod_events (account_id VARCHAR(32) NOT NULL, character_name VARCHAR(32) NOT NULL, product_code VARCHAR(16) NOT NULL, ip VARCHAR(45) NOT NULL, job_code INTEGER NOT NULL, score INTEGER NOT NULL, kills INTEGER NOT NULL, level INTEGER NOT NULL, total_score INTEGER NOT NULL, total_users INTEGER NOT NULL, successful_users INTEGER NOT NULL, reservation_no INTEGER NOT NULL, sod_code INTEGER NOT NULL, occurred_at BIGINT NOT NULL)");
    connection.Execute("CREATE TABLE IF NOT EXISTS event_entries (account_id VARCHAR(32) NOT NULL, character_name VARCHAR(32) NOT NULL, event_code INTEGER NOT NULL, occurred_at BIGINT NOT NULL, PRIMARY KEY (account_id, character_name, event_code))");
    connection.Execute("CREATE TABLE IF NOT EXISTS poll_responses (account_id VARCHAR(32) NOT NULL, character_name VARCHAR(32) NOT NULL, poll_code INTEGER NOT NULL, answer_count INTEGER NOT NULL, answer_0 INTEGER, answer_1 INTEGER, answer_2 INTEGER, answer_3 INTEGER, answer_4 INTEGER, answer_5 INTEGER, answer_6 INTEGER, answer_7 INTEGER, answer_8 INTEGER, answer_9 INTEGER, occurred_at BIGINT NOT NULL, PRIMARY KEY (account_id, poll_code))");
    connection.Execute("CREATE TABLE IF NOT EXISTS currency_events (master_clan BIGINT NOT NULL, craft BIGINT NOT NULL, aging BIGINT NOT NULL, shop BIGINT NOT NULL, potion_0 BIGINT NOT NULL, potion_1 BIGINT NOT NULL, potion_2 BIGINT NOT NULL, force_orb BIGINT NOT NULL, warp BIGINT NOT NULL, skill BIGINT NOT NULL, total BIGINT NOT NULL, tax INTEGER NOT NULL, occurred_at BIGINT NOT NULL)");
    connection.Execute("CREATE TABLE IF NOT EXISTS server_lifecycle (server_name VARCHAR(64) NOT NULL, state VARCHAR(16) NOT NULL, occurred_at BIGINT NOT NULL)");
    connection.Execute("CREATE TABLE IF NOT EXISTS pcbang_usage (server_name VARCHAR(64) NOT NULL, measured_seconds INTEGER NOT NULL, ip_value BIGINT NOT NULL, occurred_at BIGINT NOT NULL)");
    connection.Execute("CREATE TABLE IF NOT EXISTS item_log_headers (log_token VARCHAR(64) PRIMARY KEY, log_type INTEGER NOT NULL, account_id VARCHAR(32) NOT NULL, character_name VARCHAR(32) NOT NULL, ip_value BIGINT NOT NULL, flag INTEGER NOT NULL, peer_account_id VARCHAR(32) NOT NULL, peer_character_name VARCHAR(32) NOT NULL, peer_ip_value BIGINT NOT NULL, money BIGINT NOT NULL, gift_no INTEGER NOT NULL, telephone VARCHAR(16) NOT NULL, item_count INTEGER NOT NULL, occurred_at BIGINT NOT NULL)");
    connection.Execute("CREATE TABLE IF NOT EXISTS item_log_entries (log_token VARCHAR(64) NOT NULL, item_index INTEGER NOT NULL, item_code BIGINT NOT NULL, item_head BIGINT NOT NULL, item_checksum BIGINT NOT NULL, PRIMARY KEY (log_token, item_index))");
    connection.Execute("INSERT INTO priston_schema (component, version) VALUES ($1, $2) ON CONFLICT (component) DO NOTHING", {"server_runtime", "1"});
    const auto version = connection.Execute("SELECT version FROM priston_schema WHERE component = $1", {"server_runtime"});
    if (version.rows.size() != 1 || version.rows[0].size() != 1 ||
        (version.rows[0][0] != Value("1") && version.rows[0][0] != Value("2")))
        throw Error("Unsupported server runtime schema version");
    if (version.rows[0][0] == Value("1"))
    {
        connection.Execute("ALTER TABLE character_events RENAME TO character_events_v1");
        connection.Execute(characterEventsSchema);
        connection.Execute("INSERT INTO character_events (event_code, account_id, character_name, ip, product_code, race_name, job_code, occupation, experience, level, money, guid, block_seconds, occurred_at) SELECT event_code, account_id, character_name, ip, product_code, race_name, job_code, occupation, CAST(experience AS TEXT), level, money, guid, block_seconds, occurred_at FROM character_events_v1");
        connection.Execute("DROP TABLE character_events_v1");
        connection.Execute("UPDATE priston_schema SET version = $1 WHERE component = $2", {"2", "server_runtime"});
    }
    transaction.Commit();
}
std::string HashGamePassword(const std::string& password)
{
    if (password.empty() || password.size() > 255) throw Error("Password must contain 1 to 255 bytes");
    std::array<std::uint8_t, 16> salt{};
    std::array<std::uint8_t, 32> derived{};
    Platform::RandomBytes(salt.data(), salt.size());
    Platform::DerivePasswordKey(password, salt.data(), salt.size(), PasswordIterations, derived.data(), derived.size());
    return PasswordPrefix + std::to_string(PasswordIterations) + "$" + Hex(salt) + "$" + Hex(derived);
}
int AuthenticateGameAccount(const std::string& id, const std::string& password, bool requireEnabled)
{
    if (id.empty() || id.size() > 32) return -1;
    if (password.size() > 255) return -2;
    auto database = OpenGameDatabase();
    const auto account = AccountRepository(*database).Find(id);
    if (!account)
    {
        VerifyPassword(password, UnknownAccountHash());
        return -1;
    }
    if (!VerifyPassword(password, account->passwordHash)) return -2;
    if (account->blocked || (requireEnabled && !account->enabled)) return -3;
    AccountRepository(*database).RecordLogin(account->id, static_cast<std::int64_t>(std::time(nullptr)));
    return 1;
}

void CreateGameAccount(const std::string& id, const std::string& password)
{
    auto database = OpenGameDatabase();
    InitializeSchema(*database);
    const auto now = static_cast<std::int64_t>(std::time(nullptr));
    Account account{id, HashGamePassword(password), true, false};
    account.createdAt = now;
    account.updatedAt = now;
    AccountRepository(*database).Create(account);
}

bool ChangeGameAccountPassword(const std::string& id, const std::string& password)
{
    auto database = OpenGameDatabase();
    return AccountRepository(*database).SetPasswordHash(id, HashGamePassword(password),
        static_cast<std::int64_t>(std::time(nullptr)));
}

bool SetGameAccountEnabled(const std::string& id, bool enabled)
{
    auto database = OpenGameDatabase();
    return AccountRepository(*database).SetEnabled(id, enabled, static_cast<std::int64_t>(std::time(nullptr)));
}

bool SetGameAccountBlocked(const std::string& id, bool blocked)
{
    auto database = OpenGameDatabase();
    return AccountRepository(*database).SetBlocked(id, blocked, static_cast<std::int64_t>(std::time(nullptr)));
}
int CreateClanTicket()
{
    // Retain the existing clan service's 1..999 ticket range.
    std::uint32_t random = 0;
    Platform::RandomBytes(reinterpret_cast<std::uint8_t*>(&random), sizeof(random));
    return static_cast<int>(random % 999) + 1;
}
}
