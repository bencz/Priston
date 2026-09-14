#include "server/database/AccountRepository.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>

namespace
{
void Require(bool condition, const char *message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

template<typename Operation>
void MustFail(Operation operation)
{
    bool failed = false;
    try
    {
        operation();
    }
    catch (const Priston::Database::Error &)
    {
        failed = true;
    }
    Require(failed, "Expected database operation to fail");
}
}

int main(int argc, char **argv)
{
    using namespace Priston::Database;
    const bool sqlite = std::string(BackendName()) == "sqlite";
    const char *postgresTest = std::getenv("PRISTON_TEST_DATABASE");
    if (!sqlite && !postgresTest)
    {
        std::cout << "Set PRISTON_TEST_DATABASE to a disposable PostgreSQL database to exercise this adapter.\n";
        return 77;
    }
    if (sqlite && argc != 2)
    {
        return 2;
    }
    const std::string location = sqlite ? argv[1] : postgresTest;
    try
    {
        if (sqlite)
        {
            std::filesystem::remove(location);
        }
        auto connection = Open(location);
        // PostgreSQL also uses these fixed names; only use a disposable database.
        connection->Execute("DROP TABLE IF EXISTS accounts");
        connection->Execute("DROP TABLE IF EXISTS priston_schema");
        InitializeSchema(*connection);
        InitializeSchema(*connection);
        AccountRepository accounts(*connection);
        accounts.Create({"Player", "encoded-test-hash", true, false});
        Require(accounts.Find("PLAYER")->id == "player", "Account canonicalization failed");
        accounts.Create({"o'brien", "encoded-quote-hash", true, false});
        Require(accounts.Find("o'brien")->passwordHash == "encoded-quote-hash", "Quoted account ID failed");
        Require(!accounts.Find("' OR '1'='1"), "SQL injection escaped parameter binding");
        MustFail([&] { accounts.Create({"PLAYER", "another-hash", true, false}); });
        Require(accounts.SetBlocked("Player", true) && accounts.Find("player")->blocked, "Account block was not persisted");
        Require(!accounts.SetBlocked("absent", true), "Missing account update reported success");
        {
            Transaction transaction(*connection);
            accounts.Create({"rollback", "encoded-test-hash", true, false});
            MustFail([&] { Transaction nested(*connection); });
        }
        Require(!accounts.Find("rollback"), "Uncommitted account survived rollback");
        if (!sqlite)
        {
            Transaction transaction(*connection);
            accounts.Create({"failed-transaction", "encoded-test-hash", true, false});
            MustFail([&] { accounts.Create({"player", "duplicate", true, false}); });
            MustFail([&] { transaction.Commit(); });
        }
        Require(!accounts.Find("failed-transaction"), "Failed transaction was reported as committed");
        {
            Transaction transaction(*connection);
            accounts.Create({"committed", "encoded-test-hash", true, false});
            transaction.Commit();
        }
        auto values = connection->Execute("SELECT CAST($2 AS TEXT), CAST($1 AS TEXT), CAST($3 AS TEXT)", {"first", "second", std::nullopt});
        Require(values.rows[0][0] == Value("second") && values.rows[0][1] == Value("first") && !values.rows[0][2], "Parameter order or NULL handling differs across backends");
        MustFail([&] { connection->Execute("SELECT $1", {}); });
        MustFail([&] { connection->Execute("SELECT 1; DELETE FROM accounts"); });
        MustFail([&] { connection->Execute("SELECT $1", {std::string("a\0b", 3)}); });
        Require(accounts.Find("player").has_value(), "Rejected query mutated accounts");
        connection.reset();
        connection = Open(location);
        AccountRepository reopened(*connection);
        Require(reopened.Find("committed").has_value() && reopened.Find("player")->blocked, "Committed data did not survive reopening");
        connection->Execute("UPDATE priston_schema SET version = 999 WHERE component = 'accounts'");
        MustFail([&] { InitializeSchema(*connection); });
        Require(reopened.Find("player").has_value(), "Unsupported schema check destroyed data");
        std::cout << BackendName() << " persistence contracts passed\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
