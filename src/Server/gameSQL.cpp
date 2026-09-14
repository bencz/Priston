#include "Gamesql.h"

#ifdef _W_SERVER

#include "Server/database/GameDatabase.h"

#include <mutex>

namespace
{
std::once_flag databaseInitialization;

void EnsureDatabaseInitialized()
{
    std::call_once(databaseInitialization, [] {
        Priston::Database::InitializeGameDatabase();
    });
}
}

ACCOUNTDB sqlAccountDb;
CLANDB sqlClanDb;

int ACCOUNTDB::Initialize(char*, char*)
{
    EnsureDatabaseInitialized();
    return TRUE;
}

int ACCOUNTDB::LogOn(char* accountId, char* password)
{
    if (!accountId || !password)
        return -1;
    EnsureDatabaseInitialized();
    return Priston::Database::AuthenticateGameAccount(accountId, password, true);
}

int CLANDB::Initialize(char*, char*)
{
    EnsureDatabaseInitialized();
    return TRUE;
}

int CLANDB::GetTicket()
{
    return Priston::Database::CreateClanTicket();
}

#endif
