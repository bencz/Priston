#pragma once
#include "Server/database/Database.h"

namespace Priston::Database
{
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
