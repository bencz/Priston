#include "Server/database/AccountRepository.h"

#include <charconv>
#include <ctime>

namespace Priston::Database
{
namespace
{
std::string CanonicalId(std::string id)
{
    ValidateText(id);
    if (id.empty() || id.size() > 32)
    {
        throw Error("Account ID must contain 1 to 32 bytes");
    }
    for (char &character : id)
    {
        if (character >= 'A' && character <= 'Z')
        {
            character += 'a' - 'A';
        }
    }
    return id;
}

std::int64_t ParseInteger(const Value &value, const char *column)
{
    if (!value)
        throw Error(std::string("Account column is NULL: ") + column);
    std::int64_t result = 0;
    const auto parsed = std::from_chars(value->data(), value->data() + value->size(), result);
    if (parsed.ec != std::errc{} || parsed.ptr != value->data() + value->size())
        throw Error(std::string("Account column is not an integer: ") + column);
    return result;
}
}

void InitializeSchema(Connection &connection)
{
    Transaction transaction(connection);
    connection.Execute("CREATE TABLE IF NOT EXISTS priston_schema (component VARCHAR(32) PRIMARY KEY, version INTEGER NOT NULL)");
    const auto version = connection.Execute("SELECT version FROM priston_schema WHERE component = $1", {"accounts"});
    if (version.rows.empty())
    {
        connection.Execute(
            "CREATE TABLE accounts ("
            "account_id VARCHAR(32) PRIMARY KEY, "
            "password_hash TEXT NOT NULL, "
            "enabled INTEGER NOT NULL DEFAULT 1 CHECK (enabled IN (0, 1)), "
            "blocked INTEGER NOT NULL DEFAULT 0 CHECK (blocked IN (0, 1)), "
            "created_at BIGINT NOT NULL, "
            "updated_at BIGINT NOT NULL, "
            "last_login_at BIGINT NULL)"
        );
        connection.Execute("INSERT INTO priston_schema (component, version) VALUES ($1, $2)", {"accounts", "2"});
    }
    else if (version.rows[0][0] == Value("1"))
    {
        connection.Execute("ALTER TABLE accounts ADD COLUMN created_at BIGINT NOT NULL DEFAULT 0");
        connection.Execute("ALTER TABLE accounts ADD COLUMN updated_at BIGINT NOT NULL DEFAULT 0");
        connection.Execute("ALTER TABLE accounts ADD COLUMN last_login_at BIGINT NULL");
        connection.Execute("UPDATE priston_schema SET version = $1 WHERE component = $2", {"2", "accounts"});
    }
    else if (version.rows[0][0] != Value("2"))
    {
        throw Error("Unsupported accounts schema version");
    }
    connection.Execute("CREATE INDEX IF NOT EXISTS accounts_status_idx ON accounts (enabled, blocked)");
    transaction.Commit();
}

void AccountRepository::Create(const Account &account)
{
    if (account.passwordHash.empty())
    {
        throw Error("An encoded password hash is required");
    }
    connection_.Execute("INSERT INTO accounts (account_id, password_hash, enabled, blocked, created_at, updated_at, last_login_at) VALUES ($1, $2, $3, $4, $5, $6, $7)",
        {CanonicalId(account.id), account.passwordHash, account.enabled ? "1" : "0", account.blocked ? "1" : "0",
         std::to_string(account.createdAt), std::to_string(account.updatedAt),
         account.lastLoginAt ? Value(std::to_string(*account.lastLoginAt)) : std::nullopt});
}

std::optional<Account> AccountRepository::Find(const std::string &id)
{
    const auto result = connection_.Execute("SELECT account_id, password_hash, enabled, blocked, created_at, updated_at, last_login_at FROM accounts WHERE account_id = $1", {CanonicalId(id)});
    if (result.rows.empty())
    {
        return std::nullopt;
    }
    const auto &row = result.rows[0];
    if (row.size() != 7 || !row[0] || !row[1] || !row[2] || !row[3])
    {
        throw Error("Invalid stored account record");
    }
    Account account{*row[0], *row[1], *row[2] == "1", *row[3] == "1"};
    account.createdAt = ParseInteger(row[4], "created_at");
    account.updatedAt = ParseInteger(row[5], "updated_at");
    if (row[6]) account.lastLoginAt = ParseInteger(row[6], "last_login_at");
    return account;
}

bool AccountRepository::SetPasswordHash(const std::string &id, const std::string &passwordHash, std::int64_t updatedAt)
{
    if (passwordHash.empty()) throw Error("An encoded password hash is required");
    return connection_.Execute("UPDATE accounts SET password_hash = $1, updated_at = $2 WHERE account_id = $3",
        {passwordHash, std::to_string(updatedAt), CanonicalId(id)}).affectedRows == 1;
}

bool AccountRepository::SetEnabled(const std::string &id, bool enabled, std::int64_t updatedAt)
{
    return connection_.Execute("UPDATE accounts SET enabled = $1, updated_at = $2 WHERE account_id = $3",
        {enabled ? "1" : "0", std::to_string(updatedAt), CanonicalId(id)}).affectedRows == 1;
}

bool AccountRepository::SetBlocked(const std::string &id, bool blocked)
{
    return SetBlocked(id, blocked, static_cast<std::int64_t>(std::time(nullptr)));
}

bool AccountRepository::SetBlocked(const std::string &id, bool blocked, std::int64_t updatedAt)
{
    return connection_.Execute("UPDATE accounts SET blocked = $1, updated_at = $2 WHERE account_id = $3",
        {blocked ? "1" : "0", std::to_string(updatedAt), CanonicalId(id)}).affectedRows == 1;
}

bool AccountRepository::RecordLogin(const std::string &id, std::int64_t loginAt)
{
    return connection_.Execute("UPDATE accounts SET last_login_at = $1 WHERE account_id = $2",
        {std::to_string(loginAt), CanonicalId(id)}).affectedRows == 1;
}
}
