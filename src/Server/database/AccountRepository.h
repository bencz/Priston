#pragma once

#include "Server/database/Database.h"

namespace Priston::Database
{
struct Account
{
    std::string id;
    // Encoded salted password hash supplied/verified by the authentication layer.
    // This repository never compares passwords or stores a plaintext password.
    std::string passwordHash;
    bool enabled = true;
    bool blocked = false;
    std::int64_t createdAt = 0;
    std::int64_t updatedAt = 0;
    std::optional<std::int64_t> lastLoginAt;
};

// New normalized schema, independent of SQL Server's AGameUser..ZGameUser
// partitions and binary-only billing DLLs. This is not an MDF data importer.
void InitializeSchema(Connection &connection);

class AccountRepository
{
public:
    explicit AccountRepository(Connection &connection) : connection_(connection) {}
    void Create(const Account &account);
    std::optional<Account> Find(const std::string &id);
    bool SetPasswordHash(const std::string &id, const std::string &passwordHash, std::int64_t updatedAt);
    bool SetEnabled(const std::string &id, bool enabled, std::int64_t updatedAt);
    bool SetBlocked(const std::string &id, bool blocked);
    bool SetBlocked(const std::string &id, bool blocked, std::int64_t updatedAt);
    bool RecordLogin(const std::string &id, std::int64_t loginAt);
private:
    Connection &connection_;
};
}
