#pragma once

#ifdef _W_SERVER

class ACCOUNTDB
{
public:
    int Initialize(char* serverName, char* databaseName);
    int LogOn(char* accountId, char* password);
};

class CLANDB
{
public:
    int Initialize(char* serverName, char* databaseName);
    int GetTicket();
};

extern ACCOUNTDB sqlAccountDb;
extern CLANDB sqlClanDb;

#endif

// Temporary compatibility for parsing obsolete hotuk.ini keys. The new
// database layer ignores these values and does not use ODBC.
struct ODBC_CONFIG
{
    char Dsn[32];
    char Name[32];
    char Password[32];
    char Table[32];
    char Table_Id[32];
    int Table_Password;
    int Table_Play;
    int CloseAccount;
};

extern ODBC_CONFIG Odbc_Config;
