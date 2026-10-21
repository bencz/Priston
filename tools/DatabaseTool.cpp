#include "Server/database/GameDatabase.h"

#include <iostream>
#include <string>

namespace
{
void PrintUsage()
{
    std::cerr
        << "Usage:\n"
        << "  PristonDatabaseTool [--database <location>] init|check\n"
        << "  PristonDatabaseTool [--database <location>] account create|password|verify <account-id>\n"
        << "  PristonDatabaseTool [--database <location>] account enable|disable|block|unblock <account-id>\n"
        << "--database selects a SQLite file (default: priston.sqlite3) "
           "or a PostgreSQL libpq connection string.\n";
}

std::string ReadPassword()
{
    std::cerr << "Password: " << std::flush;
    std::string password;
    if (!std::getline(std::cin, password))
        throw Priston::Database::Error("Could not read password from standard input");
    return password;
}

void CheckSchema()
{
    auto connection = Priston::Database::OpenGameDatabase();
    const auto accounts = connection->Execute(
        "SELECT version FROM priston_schema WHERE component = $1", {"accounts"});
    const auto runtime = connection->Execute(
        "SELECT version FROM priston_schema WHERE component = $1", {"server_runtime"});
    if (accounts.rows.size() != 1 || accounts.rows[0][0] != Priston::Database::Value("2"))
        throw Priston::Database::Error("Accounts schema is not initialized or has an unsupported version");
    if (runtime.rows.size() != 1 || runtime.rows[0][0] != Priston::Database::Value("2"))
        throw Priston::Database::Error("Server schema is not initialized or has an unsupported version");
}
}

int main(int argc, char **argv)
{
    if (argc >= 3 && std::string(argv[1]) == "--database")
    {
        Priston::Database::SetGameDatabaseLocation(argv[2]);
        argv[2] = argv[0];
        argv += 2;
        argc -= 2;
    }
    try
    {
        if (argc == 2 && std::string(argv[1]) == "init")
        {
            Priston::Database::InitializeGameDatabase();
            CheckSchema();
            std::cout << Priston::Database::BackendName() << ": database initialized\n";
            return 0;
        }
        if (argc == 2 && std::string(argv[1]) == "check")
        {
            CheckSchema();
            std::cout << Priston::Database::BackendName() << ": schema ready\n";
            return 0;
        }
        if (argc != 4 || std::string(argv[1]) != "account")
        {
            PrintUsage();
            return 2;
        }

        Priston::Database::InitializeGameDatabase();
        const std::string operation = argv[2];
        const std::string account = argv[3];
        bool changed = true;
        bool verified = false;
        if (operation == "create")
            Priston::Database::CreateGameAccount(account, ReadPassword());
        else if (operation == "password")
            changed = Priston::Database::ChangeGameAccountPassword(account, ReadPassword());
        else if (operation == "verify")
        {
            const int result = Priston::Database::AuthenticateGameAccount(account, ReadPassword(), true);
            if (result != 1)
                throw Priston::Database::Error("Account credentials were rejected (code " +
                    std::to_string(result) + ")");
            verified = true;
        }
        else if (operation == "enable")
            changed = Priston::Database::SetGameAccountEnabled(account, true);
        else if (operation == "disable")
            changed = Priston::Database::SetGameAccountEnabled(account, false);
        else if (operation == "block")
            changed = Priston::Database::SetGameAccountBlocked(account, true);
        else if (operation == "unblock")
            changed = Priston::Database::SetGameAccountBlocked(account, false);
        else
        {
            PrintUsage();
            return 2;
        }

        if (!changed)
            throw Priston::Database::Error("Account does not exist: " + account);
        std::cout << "Account " << account << (verified ? " credentials verified\n" : " updated\n");
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << "Database operation failed: " << error.what() << '\n';
        return 1;
    }
}
