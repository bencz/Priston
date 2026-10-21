#pragma once
#include "Server/database/Database.h"

namespace Priston::Database
{
// A SQLite file or a PostgreSQL libpq connection string, from the server's
// *DATABASE key (hotuk_server.ini) or the tool's --database argument. Empty
// selects priston.sqlite3 on SQLite.
void SetGameDatabaseLocation(const std::string& location);
std::unique_ptr<Connection> OpenGameDatabase();
void InitializeGameDatabase();
void InitializeServerSchema(Connection& connection);
std::string HashGamePassword(const std::string& password);
int AuthenticateGameAccount(const std::string& id, const std::string& password, bool requireEnabled);
void CreateGameAccount(const std::string& id, const std::string& password);
bool ChangeGameAccountPassword(const std::string& id, const std::string& password);
bool SetGameAccountEnabled(const std::string& id, bool enabled);
bool SetGameAccountBlocked(const std::string& id, bool blocked);
int CreateClanTicket();
}
