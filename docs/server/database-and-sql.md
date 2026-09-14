# Database & SQL Layer

## Purpose

The Priston Tale (Classic) server uses **two completely separate persistence mechanisms** that are
frequently confused:

1. **ODBC / SQL Server layer** — accounts, billing, clan, SoD rankings, item-event logs.
   Implemented via `src/server/gameSQL.cpp`, `Gamesql.h`, and optional external DLLs
   (`SQL.DLL`, `Clan.DLL`, `URSLogin.DLL`, `ExpGameTime.DLL`). Connections go to the Microsoft
   SQL Server `.mdf` databases in `bin/Database/DATA/`.

2. **File-based character persistence** — character data, inventory, warehouse, post-box, skill
   data. Implemented entirely in `src/shared/record.cpp`. No SQL at all. Binary `.dat` files written to
   `DataServer/{userdata,userinfo,warehouse,PostBox,...}/`.

This document covers both, with the SQL layer as the primary subject. It also covers the
three async worker threads (billing SQL queue, item-log queue, event-log queue) that decouple
I/O from the game loop, and the connection-lifetime model.

---

## Key Files

| Path | Role |
|------|------|
| `src/server/gameSQL.cpp` | Implementation of `SQLDATA_BASE`, `ACCOUNTDB`, `CLANDB`. Only `ACCOUNTDB::LogOn()` and the `CLANDB` clan-ticket methods are actually implemented. All other `ACCOUNTDB` methods return 0 immediately (stubs). |
| `src/server/Gamesql.h` | Headers for `SQLDATA_BASE`, `ACCOUNTDB`, `CLANDB`, `ODBC_CONFIG`. Global externs `sqlAccountDb`, `sqlClanDb`, `Odbc_Config`. |
| `src/server/SqlStructuresh.h` | Plain C structs used as log payloads: `JUNGIP`, `_LogITEM`, `LogITEM`, `LogITEM_TRADE`, `LogGiftITEM`. |
| `src/server/PristonSQLDll.h` | `__declspec(dllimport)` declarations for the four `PristonSQLDll.lib` entry points: `SQLLoginProcess`, `SQLAddCharProcess`, `SQLDelCharProcess`, `SQLLogoutProcess`. |
| `src/server/DllServer.cpp` | The real billing I/O engine. Defines `BILL_SQL` class (wraps external DLL function pointers), `LoadLogSqlDLL()`, three worker threads (`LogSqlDataThreadProc`, `LogItemDataThreadProc`, `LogEventDataThreadProc`), and three lock-free ring-buffer queues. The global `BillSql` instance. |
| `src/server/DllServer.h` | Public API for `DllServer.cpp`: event code `#define`s (`LOG_SQL_*`, `BILLING_SQL_*`, `GAMELOG_SQL_*`, `CLAN_*`, `EGT_*`), queue/stat accessors, `LogITEM_QUE`, `LogEVENT_QUE`. |
| `src/server/OnSever.cpp` | Login thread (`LogOnThread`), logout handling. `Record_BillingLogFile()` (`src/server/OnSever.cpp:29403`) writes flat billing log files. |
| `src/shared/fileread.cpp:1234` | Global `ODBC_CONFIG Odbc_Config` definition. `SetOdbcConfig()` at line 2453 parses `*ODBC_NAME`, `*ODBC_ACCOUNT`, `*ODBC_PASSWORD` etc. from `hotuk_server.ini`. |
| `src/shared/record.cpp` | All file-based character persistence: `rsRECORD_DBASE` class, `RecDataThreadProc` async save thread, `rsInitDataBase()`, `rsCloseDataBase()`, path helpers. |
| `src/shared/record.h` | Data structures: `TRANS_RECORD_DATA`, `sGAME_SAVE_INFO`, `RECORD_SKILL`, `sQUEST_INFO`, `rsRECORD_DBASE`. |
| `src/shared/smPacket.h:944` | `srRECORD_DEFAULT_SIZE = 16384` and `srRECORD_MEMORY_SIZE = 24576` constants. |
| `src/shared/NetType.h:23` | `#define USE_NEW_SQLFUNCTIONS` — when defined (it always is in this build), the server routes `CLAN_USER_TICKET` through the built-in `sqlClanDb` ODBC path instead of `Clan.DLL`. |
| `bin/Database/DATA/*.mdf` | SQL Server data files (MSSQL 2014 Express). See database table below. |
| `bin/Server/hotuk_server.ini` | Server config file: `*ODBC_NAME`, `*ODBC_ACCOUNT`, `*ODBC_PASSWORD` lines configure the ODBC connection. |
| `bin/Client/pristontale.reg` | Registry import for `HKLM\SOFTWARE\PristonTale\GameServer`. Keys: `BillingDbIP`, `BillingDbID`, `BillingDbPwd`, `BillingDbName`, `LogDbIP`, `LogDbID`, `LogDbPwd`, `GameLogDB`. Used by external billing DLLs (not by the server's own ODBC path). |
| `bin/Server/DataServer/` | Root of file-based character data: `userdata/`, `userdata_backup/`, `userinfo/`, `warehouse/`, `deleted/`, `PostBox/`. |

---

## SQL Server Databases

All `.mdf` files are present in `bin/Database/DATA/`. Both `SodDb` and `SoD2DB` exist as separate files.

| Database (.mdf filename) | Purpose |
|--------------------------|---------|
| `accountdb` | Account table partitioned by first character of user ID into sub-tables (e.g., `AGameUser`, `BGameUser`, `0GameUser`). Columns include `userid`, `password` (column 2), a `sell` flag (column 11, non-zero means "test-access allowed"), a `block` flag (column 12). Queried by `ACCOUNTDB::LogOn()` for basic fallback auth when no external DLL is loaded. |
| `BillingDb` | External billing system database. Queried by `SQL.DLL` (e.g., `BillSql.SQLLogon`). Contains subscription data, GP codes, usage periods, PC-bang reservation records. |
| `BillingLogDb` | Billing log/audit records. Written by `SQL.DLL` on login/logout events. |
| `ClanDB` | Clan membership and ticket tables. Tables include `CT` (clan ticket: `userid`, `ChName`, `IP`, `ServerName`, `SNo`) and `UL` (user list: `IDX`, `MIDX`, `userid`, `ChName`, `ChType`, `ChLv`). Queried by `CLANDB::ClanUserTicKets()` and `GetClanSubIDX()`. |
| `GameLogDB` | Game-event logs (login, logout, character stats). Written by `SQL.DLL`'s `GameLog`/`CharLog`/`CharRecordLog` exports. |
| `ItemLogDB` | Item transaction logs. Written by `SQL.DLL`'s `LogITEMRecord`, `LogITEMTradeRecord`, `LogITEMPostRecord` exports. |
| `LogDB` | General server log. Schema cannot be determined — written entirely by `SQL.DLL` whose source is absent from the repository. |
| `PCRoom` | PC-bang (internet cafe) room / product reservation table. Used by `SQL.DLL`'s `PCUse`, `PCSearchReserv`, `PCRNoReservProduct` for time-credit billing. |
| `PCRoomLog` | PC-bang usage log. Schema cannot be determined — written entirely by `SQL.DLL` whose source is absent from the repository. |
| `PTClassPortal` | Web portal database. Used by PHP scripts in `bin/WebServer/htdocs/clanfiles/`. Not accessed by C++ server ODBC path. |
| `SodDb` | Sigma of Destruction (SoD) dungeon ranking data (older schema). Legacy — the `WithSODRecord` calls that write to this database are in a `/* */` comment block at `src/server/DllServer.cpp:133-137` and are never compiled. The active code only writes to `SoD2DB` via `WithSOD2RecordRanks`. |
| `SoD2DB` | SoD dungeon ranking data (newer schema). Written by `SQL.DLL`'s `WithSOD2RecordRanks` export — note: `GetProcAddress` uses `"WithSOD2RecordRanks"` (not `"WithSODRecordRanks"`) per `src/server/DllServer.cpp:392`. |

---

## Classes and Structs

### `SQLDATA_BASE` (`src/server/Gamesql.h:17`)

Base class providing ODBC handle management. Not instantiated directly.

| Field | Type | Visibility | Meaning |
|-------|------|------------|---------|
| `connectString` | `char[256]` | private | ODBC driver connect string built as `"DRIVER={SQL Server};SERVER=%s;DATABASE=%s;UID=%s;PWD=%s;"` |
| `databaseName` | `char[64]` | private | Target database name set by `Initialize()` |
| `env_hdl` | `SQLHENV` | public | ODBC environment handle |
| `conn_hdl` | `SQLHDBC` | public | ODBC connection handle |
| `stmt_hdl` | `SQLHSTMT` | public | ODBC statement handle (shared — not thread-safe across concurrent calls) |
| `stmt_buf` | `char[512]` | public | `wsprintf`-formatted SQL string buffer |
| `errmsg` | `char[512]` | public | Error buffer for `ShowErrorInfo()` |

**Key methods:**

| Method | Behavior |
|--------|----------|
| `Initialize(char* dbname)` | Stores `databaseName` only; does not open a connection. Returns `true`. |
| `Start_ODBC()` | Opens ODBC connection: allocates `env_hdl` → sets ODBC v3 → allocates `conn_hdl` → calls `SQLDriverConnect` with `Odbc_Config` credentials (fallback: `localhost\SQLEXPRESS`, user `c8master`, pass `c8master`). Returns `false` on failure. |
| `End_ODBC()` | Frees statement handle (`SQLFreeHandle`), disconnects (`SQLDisconnect`), frees connection and environment handles. Must be called after every `Start_ODBC()`. Returns `false` on `SQL_ERROR`. |
| `ShowErrorInfo(rc, hType, h)` | Calls `SQLGetDiagRec` and logs to `Utils_Log(LOG_ERROR, ...)`. |

**Critical gotcha:** `Start_ODBC()` / `End_ODBC()` are called **per-query**, not once at startup.
Every method in `ACCOUNTDB` or `CLANDB` that actually issues a query opens a fresh ODBC
connection and closes it afterward. This is very slow and single-threaded (protected by
`cSqlSection` in `DllServer.cpp`). `USE_NEW_SQLFUNCTIONS` in `src/shared/NetType.h:23` enables the
built-in ODBC path instead of external DLLs for clan operations.

---

### `ACCOUNTDB : SQLDATA_BASE` (`src/server/Gamesql.h:43`)

| Field | Type | Meaning |
|-------|------|---------|
| `serverName` | `char[64]` (private) | Server name; used in some external DLL calls. |

Global instance: `sqlAccountDb` (defined at `src/server/gameSQL.cpp:17`).

**Only `LogOn()` is a real implementation.** Every other method (`SQLLogon`, `CharLog`, `GameLog`, `UserStar`,
`Contribution`, `SiegeMoney`, etc.) returns `0` immediately — these are stubs whose functionality
is provided by the external `SQL.DLL` via `BillSql.*` function pointers when the DLL is loaded.

| Method | Behavior |
|--------|----------|
| `Initialize(servername, dbname)` | Sets `serverName` + calls base `Initialize(dbname)`. Returns `TRUE`. Initialization is done once during server startup; there is no explicit call traced in `OnSever.cpp` — the actual DLL loading (and `sqlClanDb` use) happens entirely through `DllServer.cpp`. |
| `LogOn(szID, szPassword)` | Opens ODBC → determines table name from first char of `szID` → executes `SELECT * FROM %sGameUser WHERE userid='%s'` → binds column 2 (`pass`), column 11 (`sell`), column 12 (`block`) → checks password, `CloseAccount`/`sell`, `block`. Returns: `TRUE` = ok, `0` = connection fail, `-1` = no account, `-2` = wrong password, `-3` = blocked/no permission. |

**`LogOn` table routing detail** (`src/server/gameSQL.cpp:185`):
- Lowercase letters (`a-z`) → convert to uppercase → `TableName = "A"` (single char, no bracket)
- Uppercase letters (`A-Z`) → `TableName = "A"` directly
- Digits (`0-9`) → `lstrcpy(TableName, "[0GameUser]")` — complete bracketed T-SQL name
- Other chars → `lstrcpy(TableName, "[9GameUser]")` — complete bracketed T-SQL name

The SQL query is always `wsprintf(stmt_buf, "SELECT * FROM %sGameUser WHERE userid='%s'", TableName, szID)`.
- For letters: resolves to e.g. `SELECT * FROM AGameUser WHERE userid='...'`
- For digits: resolves to `SELECT * FROM [0GameUser]GameUser WHERE userid='...'` — in T-SQL this parses as table name `[0GameUser]` aliased as `GameUser`. This is functional but reads oddly.

If `TableName[0] == 0` after the above logic (which cannot happen in practice), the function returns `-1` immediately (`src/server/gameSQL.cpp:216`).

---

### `CLANDB : SQLDATA_BASE` (`src/server/Gamesql.h:107`)

| Field | Type | Meaning |
|-------|------|---------|
| `serverName` | `char[64]` (private) | Clan server name. |
| `databaseName` | `char[64]` (private, shadow) | Database name (`"ClanDB"`). Note: this shadows `SQLDATA_BASE::databaseName` (which is also `char[64]` but private). |

Global instance: `sqlClanDb` (defined at `src/server/gameSQL.cpp:18`).

| Method | Behavior |
|--------|----------|
| `Initialize(servername, dbname)` | Sets `serverName` + calls base `Initialize(dbname)`. Returns `TRUE`. |
| `GetTicket()` | Returns `rand() % 1000` (not zero — retries if zero, fallback `result=1`). Local RNG only; no DB query. |
| `GetClanSubIDX(userid, chname)` | Executes `SELECT IDX FROM UL WHERE userid='...' AND ChName='...'`. **BUG:** Immediately calls `SQLFreeStmt(stmt_hdl, SQL_CLOSE)` after `SQLExecDirect` but before `SQLBindCol`/`SQLFetch`, closing the cursor before reading. Result: `SQLFetch` will always return `SQL_NO_DATA_FOUND`, so the function returns 0 and calls `End_ODBC()`. The UPDATE in `ClanUserTicKets` that uses this result will never execute (see gotcha #5 below). |
| `ClanUserTicket(userid, chname, ip, ticket, gubun)` | Opens ODBC. If `gubun > 0`: `DELETE FROM CT WHERE userid='...'`. Else: `INSERT INTO CT (userid, ChName, IP, ServerName, SNo) VALUES (...)`. Closes ODBC. Returns 0. |
| `ClanUserTicKets(userid, chname, ip, ticket, gubun, chartype, charlevel)` | Opens ODBC. Performs same CT INSERT/DELETE as `ClanUserTicket`, then calls `GetClanSubIDX()`. If `idx > 0` (never happens due to bug), executes `UPDATE UL SET ChType=%d,ChLv=%d WHERE MIDX=%d`. Closes ODBC. Returns 0. |
| `ClanPointInsert(...)` | Returns 0 — stub. |
| `ClanUserMarkNum(...)` | Returns 0 — stub. |

---

### `ODBC_CONFIG` (`src/server/Gamesql.h:132`)

Struct is declared outside `#ifdef _W_SERVER` so it compiles for both client and server.
Global instance `Odbc_Config` is **defined** at `src/shared/fileread.cpp:1234`.
The `extern` declaration is in `Gamesql.h:146`.
Populated by `SetOdbcConfig()` at `src/shared/fileread.cpp:2453` when parsing `hotuk_server.ini`.

| Field | Type | INI Key (Korean / English fallback) | Meaning |
|-------|------|--------------------------------------|---------|
| `Dsn[32]` | `char` | `*인증접속서비스` / `*ODBC_NAME` | ODBC server DSN or hostname (e.g., `127.0.0.1`) |
| `Name[32]` | `char` | `*인증접속이름` / `*ODBC_ACCOUNT` | SQL login username (e.g., `sa`) |
| `Password[32]` | `char` | `*인증접속암호` / `*ODBC_PASSWORD` | SQL login password |
| `Table[32]` | `char` | `*테이블이름` / `*ODBC_TABLE` | Override table name (rarely used) |
| `Table_Id[32]` | `char` | `*테이블계정` / `*ODBC_TABLE_IDNAME` | Table account column override |
| `Table_Password` | `int` | `*테이블암호열` / `*ODBC_TABLE_PASSWORD` | Table password column index |
| `Table_Play` | `int` | `*테이블허가열` / `*ODBC_TABLE_PLAY` | Table "allow play" column index |
| `CloseAccount` | `int` | `*테스트전용인증` / `*LOGIN_TESTER` | If set (any value present = `TRUE`), only `sell==1` accounts may log in |

**Note:** `Table_Password` and `Table_Play` are parsed into `Odbc_Config` (`src/shared/fileread.cpp:2496, 2502`) but are never read back anywhere in the source tree. The only reads of `Odbc_Config` in `src/server/gameSQL.cpp` are `.Dsn`, `.Name`, `.Password`, and `.CloseAccount` (confirmed by exhaustive grep of the source). They are dead configuration fields.

**Fallback**: If `Odbc_Config.Dsn[0] == 0`, `Start_ODBC()` uses hardcoded `localhost\SQLEXPRESS` /
`c8master` / `c8master` (`src/server/gameSQL.cpp:86`).

---

### Log Payload Structs (`src/server/SqlStructuresh.h`)

#### `_LogITEM` (item sub-record, 12 bytes)
```c
struct _LogITEM {
    DWORD dwCode;       // Item type code
    DWORD dwINo[2];     // Item serial numbers (2 DWORDs)
};
```

#### `LogITEM` — single-item log record
| Field | Type | Meaning |
|-------|------|---------|
| `size` | `int` | Struct size (set before logging) |
| `UserID[32]` | `char` | Player account ID |
| `CharName[24]` | `char` | Character name |
| `IP` | `long` | Player IP (4-byte binary) |
| `Flag` | `int` | Log type flag |
| `ItemCount` | `int` | Number of items in `Item[]` |
| `Item[32]` | `_LogITEM` | Per-item code/serial pairs |

#### `LogITEM_TRADE` — trade-item log record
| Field | Type | Meaning |
|-------|------|---------|
| `size` | `int` | Struct size |
| `UserID[32]` | `char` | Player account ID |
| `CharName[24]` | `char` | Character name |
| `IP` | `long` | Player IP (4-byte binary) |
| `Flag` | `int` | Log type flag |
| `TUserID[32]` | `char` | Trade partner account ID |
| `TCharName[24]` | `char` | Trade partner character name |
| `TIP` | `long` | Trade partner IP |
| `Money` | `int` | Money amount traded |
| `ItemCount` | `int` | Number of traded items |
| `Item[32]` | `_LogITEM` | Traded items |

#### `LogGiftITEM` — gift/post-item log record
| Field | Type | Meaning |
|-------|------|---------|
| `size` | `int` | Struct size |
| `UserID[32]` | `char` | Sender account ID |
| `CharName[24]` | `char` | Sender character name |
| `IP` | `long` | Sender IP |
| `Flag` | `int` | Log flag (gift type 13 referenced in comment: "선물보내기13") |
| `GNo` | `long` | Gift number/ID (선물번호) |
| `TEL[16]` | `char` | Sender phone number (발신자 전화번호) |
| `Gitem` | `_LogITEM` | The gifted item |

#### `JUNGIP` — IP range for PC-bang IP recording
| Field | Type | Meaning |
|-------|------|---------|
| `IPCount` | `int` | Number of IPs in array |
| `IP[1024]` | `DWORD` | IP address list (`JUNGIP_MAX = 1024`) |

---

### `BILL_SQL` (`src/server/DllServer.cpp:264`)

Internal class holding all external DLL function pointers. Singleton `BillSql` defined at `DllServer.cpp:430`.
Constructor zero-initializes all members (`ZeroMemory(this, sizeof(BILL_SQL))`).

**DLLs loaded by `BILL_SQL::Init()` (`DllServer.cpp:347`):**

| DLL Name | When loaded | Function pointers loaded |
|----------|-------------|--------------------------|
| `Clan.DLL` | If `LoadLibrary("Clan")` succeeds | `GetTicket`, `ClanUserTicKet` (note K capitalization), `ClanUserTicKets`, `ClanPointInsert`, `ClanUserMarkNum` |
| `SQL.DLL` | If `LoadLibrary("SQL")` succeeds | `SQLLogon`, `SQLLogout`, `EventSQLLogon`, `EventSQLLogout`, `CharLog`, `GameLog`, `CharRecordLog`, `UserUseTime`, `PCUseTime`, `SetGameUser`, `GetGPCode`, `PCUse`, `PCSearchReserv`, `ChangeUseridGPCodeGame`, `PCRNoReservProduct`, `SetAllGameUser`, `ServerDown`, `ServerExit`, `LogITEMRecord`, `LogITEMTradeRecord`, `LogITEMPostRecord`, `IPRecord`, `IPRecordTime`, `WithSOD2RecordRanks` (the export name — stored in `WithSODRecordRanks` pointer, see DllServer.cpp:392), `UserStar`, `UserStarRecord`, `Contribution`, `ClanMoney`, `EventJoin`, `SiegeMoney`, `SiegeMoneyTax`, `PollRecord` |
| `URSLogin.DLL` | If `LoadLibrary("URSLogin")` succeeds | `URSLoginIP`, `URSLogoutIP`, `URSLogoutIPBlock`, `Expined` |
| `ExpGameTime.DLL` | If `LoadLibrary("ExpGameTime")` succeeds | `GetExpGameTime` |

`UseDLL_Code` is set to `LOAD_DLL_SQL` (1) if `SQL.DLL` loaded, then overwritten to `LOAD_DLL_URS` (2) if `URSLogin.DLL` also loaded (URS overrides SQL for `UseDLL_Code`), or remains `LOAD_DLL_NONE` (0) if neither loaded.

`LoadLogSqlDLL()` (defined at `DllServer.cpp:485`) is the bootstrap function:
1. Calls `InitializeCriticalSection(&cSqlSection)`
2. Calls `nSprite_Init()`
3. Calls `BillSql.Init()`
4. If successful, calls `BillSql.SetAllGameUser()` (to mark all users offline in billing DB)
5. Sets `UseDLL_Expined = TRUE` if `BillSql.Expined` is non-null

`LoadLogSqlDLL()` is called from `LogSqlDataThreadProc` (`DllServer.cpp:541`) at thread startup. After `LoadLogSqlDLL()` returns, the thread sets `Server_SqlReady = TRUE` (`DllServer.cpp:542`) — this flag is the global ready signal, set in the worker thread, not inside `LoadLogSqlDLL()` itself.

---

### `sLOG_SQLDATA` (`src/server/DllServer.cpp:47`)

Internal entry in the billing SQL queue ring buffer. Up to 2048 entries (`LOG_SQL_BUFF_MAX`).

| Field | Type | Meaning |
|-------|------|---------|
| `dwRecCode` | `DWORD` | Event type (see event codes table below) |
| `szUserID[32]` | `char` | Account ID |
| `szCharName[32]` | `char` | Character name |
| `szRace[16]` | `char` | Race string: `"Tempskron"` or `"Moryon"` |
| `szOccupation[16]` | `char` | Class string: `"Fighter"`, `"Archer"`, etc. |
| `Occupation` | `int` | Numeric class code for DLL (different mapping from game JOB_CODE — see table below) |
| `dwExpPoint` | `DWORD` | Experience (32-bit, legacy cast of Exp64) |
| `Exp64` | `INT64` | Experience (64-bit) |
| `Level` | `DWORD` | Character level |
| `dwMoney` | `DWORD` | Gold |
| `szIP[16]` | `char` | Client IP string |
| `szGuid[128]` | `char` | Billing GUID (from `SQL.DLL`) |
| `szGPCode[16]` | `char` | GP (game point) product code |
| `DisuseDay` | `time_t` | Billing subscription expiry |
| `UsePeriod` | `int` | Billing play time remaining (seconds) |
| `PC_RNo` | `int` | PC-bang reservation number |
| `Time` | `int` | Block time (minutes) or play time |
| `lpPlayInfo` | `rsPLAYINFO*` | Back-pointer to player session (used to write billing state back after async result) |
| `dwConnectCode` | `DWORD` | `lpPlayInfo->dwConnectCount` at enqueue time (stale-pointer guard) |

---

### Internal Event Structs (`src/server/DllServer.cpp:108`)

Used in the Event Log Queue (`LogEVENT_QUE`):

#### `sLOG_EVENT`
```c
struct sLOG_EVENT {
    char szID[32];
    char szName[32];
    char szGPCode[16];
    char szIP[16];
    int  Param[32];
};
```

#### `sCLAN_EVENT`
```c
struct sCLAN_EVENT {
    char szID[32];
    char szName[32];
    char szIP[16];
    int  TicketNum;
    int  Param[8];
};
```

#### `POLL` (poll/survey answer)
```c
struct POLL {
    int  size;
    char UserID[32];
    char CharID[32];
    int  PollCode;
    int  PollCount;
    int  PollItem[10];
};
```

---

## Event Codes (Queue Message Types)

All defined in `src/server/DllServer.h`:

| Constant | Value | Queue | Meaning |
|----------|-------|-------|---------|
| `LOG_SQL_LOGIN` | `0x000` | Billing SQL | Account login → calls `SQLLoginProcess()` from `PristonSQLDll.lib` |
| `LOG_SQL_NEWCHAR` | `0x001` | Billing SQL | New character created → `SQLAddCharProcess()` + `CharRecordLog`/`CharLog` |
| `LOG_SQL_DELCHAR` | `0x002` | Billing SQL | Character deleted → `SQLDelCharProcess()` + `CharRecordLog`/`CharLog` |
| `LOG_SQL_LOGOUT` | `0x003` | Billing SQL | Character logout → `SQLLogoutProcess()` + `CharRecordLog`/`CharLog` |
| `GAMELOG_SQL_LOGIN` | `0x100` | Billing SQL | Game-session login (commented out in thread, currently no-op) |
| `GAMELOG_SQL_LOGOUT` | `0x101` | Billing SQL | Game-session logout → calls `URSLogoutIPBlock` or `URSLogoutIP` |
| `GAMELOG_SQL_SOD` | `0x102` | Event Log | SoD dungeon result → `BillSql.WithSODRecordRanks(...)` |
| `GAMELOG_SQL_STARPOINT` | `0x104` | Event Log | Star points earned → `BillSql.UserStarRecord` or `UserStar` |
| `GAMELOG_SQL_GIVEMONEY` | `0x106` | Event Log | Contribution/donation → `BillSql.Contribution` |
| `GAMELOG_SQL_CLANMONEY` | `0x107` | Event Log | Clan siege money change → `BillSql.SiegeMoney` or `ClanMoney` |
| `GAMELOG_SQL_SIEGETAX` | `0x108` | Event Log | Castle siege tax recording → `BillSql.SiegeMoneyTax` |
| `GAMELOG_SQL_POLLRECORD` | `0x109` | Event Log | Poll/survey answer → `BillSql.PollRecord` |
| `GAMELOG_SQL_EVENTJOIN` | `0x110` | Event Log | Event participation → `BillSql.EventJoin` |
| `BILLING_SQL_LOGOUT` | `0x201` | Billing SQL | Billing logout → `BillSql.SQLLogout` |
| `BILLING_SQL_PCUSE` | `0x202` | Billing SQL | PC-bang usage registration → `BillSql.PCUse` |
| `BILLING_SQL_PC_SRESERV` | `0x203` | Billing SQL | PC-bang reservation check → `BillSql.PCSearchReserv` |
| `BILLING_SQL_PC_TIME` | `0x204` | Billing SQL | PC-bang time product add → `BillSql.PCRNoReservProduct` |
| `BILLING_SQL_BILL_CHANGE` | `0x205` | Billing SQL | Billing plan change → `BillSql.ChangeUseridGPCodeGame` |
| `BILLING_SQL_EVENT_LOGIN` | `0x206` | Billing SQL | Event-mode login → `BillSql.EventSQLLogon` |
| `BILLING_SQL_EVENT_LOGOUT` | `0x207` | Billing SQL | Event-mode logout → `BillSql.EventSQLLogout` |
| `BILLING_URS_EXPINED` | `0x400` | Billing SQL | URS subscription expiry check → `BillSql.Expined` |
| `CLAN_USER_TICKET` | `0x801` | Event Log | Clan membership ticket → `sqlClanDb.ClanUserTicKets` (when `USE_NEW_SQLFUNCTIONS`) or `BillSql.ClanUserTicKets`/`BillSql.ClanUserTicket` |
| `CLAN_INSERT_POINT` | `0x802` | Event Log | Clan point insert → `BillSql.ClanPointInsert` |
| `CLAN_GET_MARKCODE` | `0x803` | Event Log | Clan mark code query → `BillSql.ClanUserMarkNum` |
| `EGT_GET_EXPGAMETIME` | `0x901` | Billing SQL | Timed-game-time check (Vietnam market) → `BillSql.GetExpGameTime` |

---

## Async Threading Architecture

The server uses **three dedicated I/O worker threads**, all suspended when idle (`SuspendThread`/`ResumeThread`). The game loop never blocks on SQL.

### Thread 1: Billing SQL Queue (`LogSqlDataThreadProc`, `DllServer.cpp:521`)

- **Buffer**: Ring buffer of `sLOG_SQLDATA[2048]` (`LOG_SQL_BUFF_MAX`), protected by `cLogSqlSection` (Critical Section).
- **Overflow**: If `(LogSqlDataCount - LogSqlSendCount) >= LOG_SQL_BUFF_LIMIT (1023)`, the new entry is dropped and `LogSqlLossCount++` (`DllServer.cpp:1093`).
- **Startup**: On first `ResumeThread`, calls `LoadLogSqlDLL()` then sets `Server_SqlReady = TRUE`.
- **Consumer**: On each `ResumeThread()`, the thread drains all pending entries. Each entry's `dwRecCode` dispatches to one of: `SQLLoginProcess`, `SQLAddCharProcess`, `SQLDelCharProcess`, `SQLLogoutProcess` (from `PristonSQLDll.lib`), or the matching `BillSql.*` function pointer.
- **Billing state write-back**: After async DLL calls that return new billing data (e.g., `BILLING_SQL_PCUSE`), the thread re-enters `cSerSection` and updates `lpPlayInfo->dwPeriodTime`, `lpPlayInfo->DisuseDay`, etc. — but only if `lpPlayInfo->dwConnectCount == logSqlData.dwConnectCode` (stale-pointer guard).
- **Critical section for DLL calls**: `cSqlSection` (distinct from `cLogSqlSection`) serializes all DLL function calls.
- **Thread creation**: In `InitLogSql()` (`DllServer.cpp:1039`) via `CreateThread`.

### Thread 2: Item Log Queue (`LogItemDataThreadProc`, `DllServer.cpp:1998`)

- **Buffer**: Ring buffer of `LogITEM_QUE[1024]` (`LOG_ITEM_QUE_MAX`), each entry holds a type code and a `char[sizeof(LogITEM_TRADE)]` payload.
- **Overflow limit**: `LOG_ITEM_QUE_MASK = 1023`.
- **Payload types**: `1` = `LogITEM` (general item log), `2` = `LogITEM_TRADE` (trade log), `3` = `LogGiftITEM` (gift/post log).
- **Consumer**: Calls `BillSql.LogITEMRecord`, `BillSql.LogITEMTradeRecord`, `BillSql.LogITEMPostRecord`.
- **Thread creation**: Lazy — created on first `b_PushLogItemQue()` call only if `BillSql.LogITEMRecord` and `BillSql.LogITEMTradeRecord` are non-null.
- **Note**: Unlike the billing SQL queue, uses `cSerSection` (the main server critical section) to dequeue, not a dedicated CS.

### Thread 3: Event Log Queue (`LogEventDataThreadProc`, `DllServer.cpp:2150`)

- **Buffer**: Ring buffer of `LogEVENT_QUE[256]` (`LOG_EVENT_QUE_MAX`), each entry holds a type code and `char[512]` payload.
- **Overflow limit**: `LOG_EVENT_QUE_MASK = 255`.
- **Payload types**: Uses `sLOG_EVENT` (32 `int` Params + ID/name/GPCode/IP strings) or `sCLAN_EVENT` (8 `int` Params + ID/name/IP + ticket).
- **Consumer**: Dispatches `GAMELOG_SQL_SOD`, `GAMELOG_SQL_STARPOINT`, `GAMELOG_SQL_GIVEMONEY`, `CLAN_USER_TICKET`, `CLAN_INSERT_POINT`, `CLAN_GET_MARKCODE`, `GAMELOG_SQL_EVENTJOIN`, `GAMELOG_SQL_CLANMONEY`, `GAMELOG_SQL_SIEGETAX`, `GAMELOG_SQL_POLLRECORD`.
- **Thread creation**: Lazy — created on first `b_PushLogEventQue()` call.

---

## Login / Authentication Data Flow

```
CLIENT sends login packet
        |
SERVER receives → pushes LOGACCOUNT_INFO to logon queue
        |
LogOnThread (OnSever.cpp)
    switch(UseDLL_Code):
      LOAD_DLL_URS  → bUrs_LoginIP(ID, PW, IP)
                        → calls URSLoginIP() from URSLogin.DLL  (synchronous, no cSqlSection)
      LOAD_DLL_SQL  → bSql_LogOn(ID, PW, IP, GPCode, ...)
                        → calls BillSql.SQLLogon() from SQL.DLL  (synchronous, under cSqlSection)
      LOAD_DLL_NONE → sqlAccountDb.LogOn(ID, PW)
                        → ODBC query to accountdb.[X]GameUser (synchronous, per-connection)
        |
    val == TRUE → player allowed in, billing state set on lpPlayInfo
        |
    RecordLogSql(LOG_SQL_LOGIN, ...) → pushes to billing SQL queue (async)
```

The async billing SQL queue then calls `SQLLoginProcess(userID)` from `PristonSQLDll.lib`
in a background thread.

**Duplicate login prevention** (`OnSever.cpp`): Before calling `bSql_LogOn`, the logon
thread scans `rsPlayInfo[0..CONNECTMAX]` for any existing session with the same user ID. If found
and the last receive was > 60 seconds ago, the old session is `DisconnectUser()`-ed; otherwise
`val = -4` (already connected).

**Pending logout check**: If `bSql_GetQueLogOut(ID)` finds a pending
`BILLING_SQL_LOGOUT` for the same ID in the billing queue, login is deferred (`val = 0`).

---

## Logout / Character Save Data Flow

```
Player disconnects or sends logout
        |
Server:
  1. RecordLogSql(LOG_SQL_LOGOUT, ...) → async billing queue
  2. bSql_Logout(ID, charname, IP, GPCode, DisuseDay, UsePeriod, guid, PCRNo)
       → async queue entry BILLING_SQL_LOGOUT
  3. Character data upload:
       Client sends TRANS_RECORD_DATAS fragments (up to ~16KB split in TRANS_RECORD_LEN chunks)
       Server rsRECORD_DBASE::RecvRecordDataFromClient() reassembles and validates
         - Checks CharForm code, level change sanity (max 2 levels jump), exp/money plausibility
         - If dead (Life[0]==0), resets to start town position (Tempskron: PlayStageNum=START_FIELD_NUM,
           PosX=746752, PosZ=-4464384; Moryon: PlayStageNum=START_FIELD_MORYON, PosX=505344, PosZ=18948864)
           (src/shared/record.cpp:2900-2913)
         - Writes szMasterID = lpPlayInfo->szID
         - Saves directly (fwrite) to DataServer\userdata\<hash>\<charname>.dat
           using max(TransRecordData.size, srRECORD_DEFAULT_SIZE=16384) bytes
```

Billing async thread processes `LOG_SQL_LOGOUT` → `SQLLogoutProcess(ID, charname, race, occupation, exp, level)` from `PristonSQLDll.lib`.

---

## File-Based Character Persistence (`src/shared/record.cpp`)

**This is entirely separate from SQL.** No SQL calls. No ODBC.

### Directory Layout

```
DataServer/
  userdata/<hash>/<charname>.dat       ← TRANS_RECORD_DATA binary blob
  userdata_backup/<hash>/<charname>.dat ← CopyFile backup before each save
  userinfo/<hash>/<accountid>.dat      ← sPLAY_USER_DATA (char list per account)
  warehouse/<hash>/<accountid>.dat     ← Warehouse/storage TRANS_WAREHOUSE
  deleted/<charname>.dat               ← Moved here on character deletion
  PostBox/<hash>/<accountid>.dat       ← In-game mail item list
```

`<hash>` = `GetUserCode(name)` (`src/shared/record.cpp:160`): sum of each byte of the name, with lowercase
converted to uppercase before summing. Result range 0–255. This shards files into up to 256 subdirectories.

### `TRANS_RECORD_DATA` (`src/shared/record.h:137`)

The on-disk character save structure. Header string: `"RC 1.50"` (pointed to by global `szRecordHeader`). Version number: `dwRecordVersion = 150`.

| Field | Type | Meaning |
|-------|------|---------|
| `size` | `int` | Struct size in bytes |
| `code` | `int` | `smTRANSCODE_RECORDDATA` while valid, cleared to 0 after save |
| `szHeader[8]` | `char` | Magic `"RC 1.50"` |
| `smCharInfo` | `smCHAR_INFO` | Full character stats/attributes (see character system doc) |
| `GameSaveInfo` | `sGAME_SAVE_INFO` | Game-session state (see below) |
| `ThrowItemInfo[THROW_ITEM_INFO_MAX]` | `sTHROW_ITEM_INFO[]` | Dropped items pending pickup |
| `ThrowItemCount` | `int` | Count of dropped items |
| `ItemCount` | `int` | Inventory item count |
| `ItemSubStart` | `int` | Sub-item start index |
| `DataSize` | `int` | Used bytes in `Data[]` |
| `Data[sizeof(sRECORD_ITEM)*200]` | `BYTE[]` | Raw item data (up to `RECORD_ITEM_MAX=200` `sRECORD_ITEM` structs) |

### `sGAME_SAVE_INFO` (`src/shared/record.h:61`)

Fields saved alongside character stats. Listed in struct order:

| Field | Type | Meaning |
|-------|------|---------|
| `Head` | `DWORD` | Magic / version header |
| `PlayStageNum` | `int` | Field/zone the player was in at logout |
| `CameraMode` | `int` | Camera mode setting |
| `PosX, PosZ` | `int` | Logout world coordinates |
| `LastMoeny` | `int` | Unsaved money delta (note: typo in field name — "Moeny" not "Money") |
| `dwChkSum_CharInfo` | `DWORD` | Checksum of character info — computed by `GetCharInfoCode()` (`record.cpp:490`) and stored at save time (`record.cpp:1042`, `2377`, `5162`). **Never read back or compared at load time.** All three source occurrences are writes. This is a planned-but-unimplemented integrity check — the field is populated but the server never rejects a save because of a mismatch. Confirmed by exhaustive grep of `dwChkSum_CharInfo` across all `.h`/`.cpp` files. |
| `SkillInfo` | `RECORD_SKILL` | 16-slot skill points, mastery, shortkeys |
| `SaveTime` | `int` | Server `time_t` when saved |
| `PCRNo` | `int` | PC-bang room number |
| `EventPlay[2]` | `short` | Event play state |
| `sPetInfo[2]` | `short` | Pet state |
| `sPotionUpdate[2]` | `short` | Potion update flags |
| `sPotionCount[3][4]` | `short` | Potion count per type |
| `wForceOrbUsing[2]` | `WORD` | Force orb active state: [0]=FO1 code, [1]=time remaining (sec) |
| `dwLevelQuestLog` | `DWORD` | Level quest log bitmask |
| `ShortKey_NormalAttack` | `int` | Default attack key assignment |
| `BlessCastleTax` | `int` | Bless castle tax cache |
| `dwBlessCastleMaster` | `DWORD` | Bless castle master clan code |
| `dwElementaryQuestLog` | `DWORD` | Elementary quest log bitmask |
| `dwTime_PrimeItem_X2` | `DWORD` | Expiry timestamp: x2 EXP rate item |
| `dwTime_PrimeItem_ExpUp` | `DWORD` | Expiry timestamp: EXP-up item |
| `dwTime_PrimeItem_VampCuspid` | `DWORD` | Expiry timestamp: Vampire Cuspid effect |
| `dwTime_PrimeItem_ManaRecharg` | `DWORD` | Expiry timestamp: Mana Recharge effect |
| `dwPrimeItem_PackageCode` | `DWORD` | Active package code |
| `dwTime_PrimeItem_MightofAwell` | `DWORD` | Expiry timestamp: Might of Awell +300 |
| `dwTime_PrimeItem_MightofAwell2` | `DWORD` | Expiry timestamp: Might of Awell +500 |
| `dwTime_PrimeItem_ManaReduce` | `DWORD` | Expiry timestamp: Mana reduce effect |
| `dwTime_PrimeItem_PhenixPet` | `DWORD` | Expiry timestamp: Phoenix pet |
| `dwTime_PrimeItem_HelpPet` | `DWORD` | Expiry timestamp: Helper pet |
| `dwTime_PrimeItem_VampCuspid_EX` | `DWORD` | Expiry timestamp: Vampire Cuspid EX |
| `dwTime_PrimeItem_StaminaReduce` | `DWORD` | Expiry timestamp: Stamina reduce effect |
| `TotalSubExp` | `int` | Accumulated sub-exp earned client-side |
| `TotalMoney` | `int` | Accumulated money earned client-side |
| `TotalExp` | `int` | Accumulated exp earned client-side |
| `szMasterID[32]` | `char` | Account ID that owns this character |
| `QuestInfo` | `sQUEST_INFO` | Active quest state |
| `LastQuestInfo` | `sLAST_QUEST_INFO` | Completed quest history (32-entry ring, `LAST_QUEST_MAX=32`) |
| `TT_ServerID` | `DWORD` | Tournament server transfer ID |
| `wLifeBoosterUsing[2]` | `WORD` | Life booster active state |
| `wManaBoosterUsing[2]` | `WORD` | Mana booster active state |
| `wStaminaBoosterUsing[2]` | `WORD` | Stamina booster active state |
| `wSkillDelayUsing[2]` | `WORD` | Skill delay item state |
| `dwTemp2[34]` | `DWORD` | Reserved buffer |

### `rsRECORD_DBASE` class (`src/shared/record.h:202`, `src/shared/record.cpp`)

One instance per connected player session (stored via `rsPLAYINFO::lpRecordBase`).

| Method | Description |
|--------|-------------|
| `MakeRecordData(charInfo, items, items2)` | Packages character state into `TransRecordData`. Client-side. |
| `ResotrRecordData(charInfo, items, items2)` | Unpacks loaded data back into live character state. Client-side. |
| `SendRecordDataToServer(sock)` | Splits `TransRecordData` into `TRANS_RECORD_DATAS` fragments (size `TRANS_RECORD_LEN = smSOCKBUFF_SIZE-32`) and sends. Client-side. |
| `RecvRecordDataFromClient(lpTransRecord, playInfo)` | Server reassembles fragments. On completion, validates and saves directly via `fwrite`. Returns negative codes on validation failure. |
| `SendRecordDataToClient(playInfo, szName, sock, Mode)` | Server reads `.dat` file and sends to client in fragments. Called during character load. |
| `InsertCharData(szID, szName, Mode)` | Creates a new empty character `.dat` in `userdata/` and registers it in `userinfo/`. |
| `DeleteCharData(szID, szName)` | Moves character `.dat` to `deleted/` directory. |
| `IsData(szName)` | Checks if character `.dat` exists in `userdata/`. |
| `SendUserDataToClient(szID, sock, szServerID)` | Reads `userinfo/<hash>/<id>.dat` (character list) and sends character selection data to client. |
| `SaveThrowData(szName, list, count, money)` | Saves dropped item list to a `.throw` file alongside the character data. |

### Async File Save Thread (`RecDataThreadProc`, `src/shared/record.cpp:4547`)

There are **two separate character save paths**:

**Path 1 (direct, in `RecvRecordDataFromClient`)**: The character save happens synchronously
within `RecvRecordDataFromClient` (line ~2920). Uses `srRECORD_DEFAULT_SIZE = 16384` as minimum
write size:
```cpp
size = TransRecordData.size;
if ( size < srRECORD_DEFAULT_SIZE ) size = srRECORD_DEFAULT_SIZE;
fwrite( &TransRecordData, size, 1, fp );
```

**Path 2 (async thread via `rsSaveRecData`)**: A separate write thread with ring buffer
`sREC_DATABUFF[128]` (`REC_DATABUFF_MAX=128`). Protected by `cRecDataSection` (Critical Section).
The thread uses a hardcoded minimum of **16000** bytes (not `srRECORD_DEFAULT_SIZE`):
```cpp
// src/shared/record.cpp:4586
size = recDataBuff[cnt].TransRecData.size;
if ( size < 16000 ) size = 16000;
fwrite( &recDataBuff[cnt].TransRecData, size, 1, fp );
```

Both paths:
1. Call `CopyFile(szFileName, szBackupFileName, FALSE)` first (backup)
2. Open the target file with `fopen(szFileName, "wb")` and `fwrite`

The thread is created in `rsInitDataBase()` (`record.cpp:4604`) and runs forever, suspending when idle.

---

## ORM/DLL Abstraction Pattern

The codebase uses a two-tier abstraction for billing functions:

**Tier 1 (fallback, built-in ODBC):** `ACCOUNTDB`, `CLANDB` classes in `gameSQL.cpp`. Used when no external DLL is loaded (`LOAD_DLL_NONE`), or for clan ticket operations when `USE_NEW_SQLFUNCTIONS` is defined. Only basic `LogOn` and clan CT table operations work.

**Tier 2 (external DLL):** `BILL_SQL` in `DllServer.cpp` loads function pointers from `SQL.DLL`/`Clan.DLL`/`URSLogin.DLL`. These DLLs connect to `BillingDb`, `ClanDB`, `GameLogDB` etc. using credentials from the Windows Registry (`HKLM\SOFTWARE\PristonTale\GameServer`), not from `Odbc_Config`. Source for `SQL.DLL` and `Clan.DLL` is **not** in the source tree.

**`PristonSQLDll.lib`** is a pre-built static library providing four entry points (`SQLLoginProcess`, `SQLAddCharProcess`, `SQLDelCharProcess`, `SQLLogoutProcess`) that are linked directly into the server binary and called from `LogSqlDataThreadProc`.

---

## Billing Log File (Flat File)

`Record_BillingLogFile()` (`src/server/OnSever.cpp:29403`) writes a supplemental flat text log:

- Path: `LogFile\(Billing)M-D.log` (per calendar day)
- Format: `H:M:S - ID( <id> ) Name( <name> ) IP( <ip> ) - DisuseDay(<t>) dwPeriodTime(<t>) tTime(<t>) PcUse(<n>)`
- Called at session expiry checks in `OnSever.cpp`

---

## Occupation / JOB_CODE Mapping for Billing DLL

`RecordLogSql()` (`DllServer.cpp:1088`) and `RecordGameLogSql()` (`DllServer.cpp:1186`) both map
game `JOB_CODE` (1–10) to a string (`szOccupation`) and a numeric code (`Occupation`) for the billing DLL.
The mappings differ for classes 9 and 10:

| JOB_CODE | szOccupation | Occupation (RecordLogSql) | Occupation (RecordGameLogSql) | Race |
|----------|--------------|---------------------------|-------------------------------|------|
| 1 | Fighter | 2 | 2 | Tempskron |
| 2 | Mechanician | 1 | 1 | Tempskron |
| 3 | Archer | 4 | 4 | Tempskron |
| 4 | Pikeman | 3 | 3 | Tempskron |
| 5 | Atalanta | 7 | 7 | Moryon |
| 6 | Knight | 6 | 6 | Moryon |
| 7 | Magician | 5 | 5 | Moryon |
| 8 | Priestess | 8 | 8 | Moryon |
| 9 | Assassine | **8** | **5** | Tempskron |
| 10 | Shaman | **8** | **5** | Moryon |

Race determination: `JobCode <= 4 || JobCode == 9` → `"Tempskron"`, else → `"Moryon"`.
This is consistent across both functions.

---

## Non-Obvious Conventions & Gotchas

1. **Per-query ODBC connections**: `SQLDATA_BASE::Start_ODBC()` / `End_ODBC()` are called for every single query in the built-in path. There is no connection pooling. Concurrent calls would race on the shared `stmt_hdl` — protected by `cSqlSection` critical section in `DllServer.cpp`.

2. **`USE_NEW_SQLFUNCTIONS`** (`src/shared/NetType.h:23`): Always `#define`d in this codebase. When defined, the `CLAN_USER_TICKET` handler in `LogEventDataThreadProc` calls `sqlClanDb.ClanUserTicKets` then `break`. The fallback `sqlClanDb.ClanUserTicket` call at `DllServer.cpp:2291` is dead code — the `break` at line 2289 exits the switch before it is reached. This is effectively resolved: the code always uses `ClanUserTicKets`.

3. **DLL loading order matters**: If both `SQL.DLL` and `URSLogin.DLL` are present, `UseDLL_Code` ends up as `LOAD_DLL_URS` (2) because `URSLogin.DLL` is loaded after `SQL.DLL` and overwrites the value. URS mode skips billing subscription checks entirely. Both DLLs are still loaded; only `UseDLL_Code` is overwritten.

4. **Pointer lifetime in async queue**: `sLOG_SQLDATA.lpPlayInfo` is a raw pointer to a live `rsPLAYINFO` session. Validity is checked by comparing `lpPlayInfo->dwConnectCount == logSqlData.dwConnectCode` before use. If the player disconnected while the event was queued, the write-back is silently skipped.

5. **`GetClanSubIDX` bug** (`src/server/gameSQL.cpp:480`): `SQLFreeStmt(stmt_hdl, SQL_CLOSE)` is called **immediately after** `SQLExecDirect` and **before** `SQLBindCol`/`SQLFetch`. This closes the cursor, so `SQLFetch` always returns `SQL_NO_DATA_FOUND`. The function always returns 0. Consequence: `ClanUserTicKets` always sees `idx = 0`, so the `UPDATE UL SET ChType...WHERE MIDX=%d` branch is never reached. The `UL` table's `ChType` and `ChLv` columns are never updated by the built-in ODBC path.

6. **`GetClanSubIDX` connection leak**: When `SQLFetch` returns `SQL_NO_DATA_FOUND`, the function calls `End_ODBC()`. But `ClanUserTicKets` called `Start_ODBC()` before invoking `GetClanSubIDX`, and after the function returns, `ClanUserTicKets` calls `End_ODBC()` again. Double-close of ODBC handles — the second `End_ODBC()` operates on null/freed handles. The current `End_ODBC()` implementation checks for null before closing, so this may not crash but is still wrong.

7. **SQL injection**: The `LogOn` query uses `wsprintf`-formatted string with `szID` directly interpolated without escaping: `"SELECT * FROM %sGameUser WHERE userid='%s'"`. A user ID containing a single quote (`'`) would break the SQL. No escaping is performed anywhere in `gameSQL.cpp`.

8. **Two save paths, two minimum sizes**: The direct save in `RecvRecordDataFromClient` uses `srRECORD_DEFAULT_SIZE = 16384` (from `src/shared/smPacket.h:944`). The async `RecDataThreadProc` uses hardcoded `16000`. These are slightly different minimum sizes. The discrepancy means a file saved by one path may be slightly smaller than expected by the other.

9. **Character file naming convention**: Character file names are the character's in-game display name (e.g., `Panzer.dat`), NOT the account ID. Multiple characters per account are tracked via `userinfo/<hash>/<accountid>.dat`.

10. **Reserved Windows device names**: For IDs of length 3–4 starting with `COM` or `LPT` (e.g., `COM1`–`COM9`, `LPT1`–`LPT9`), and for IDs of length 3 equal to `PRN` or `CON`, a full-width `＃` prefix (Unicode `FF03`, rendered as Korean `＃`) is prepended to the filename to avoid OS conflicts (`src/shared/record.cpp:190–209`). The hash-based subdirectory is based on the original (unprefixed) name.

11. **`sGAME_SAVE_INFO.LastMoeny` typo**: The field is spelled `LastMoeny` (not `LastMoney`) in the C++ source (`src/shared/record.h:67`). This is a long-standing source-level typo — the binary format uses that spelling.

12. **`Odbc_Config` cross-file linkage**: The global is **defined** in `src/shared/fileread.cpp:1234` but declared `extern` in `src/server/Gamesql.h:146`. Both files reference it. The `Gamesql.h` include of `ODBC_CONFIG` struct is outside `#ifdef _W_SERVER` so the struct itself compiles for client builds; but the `extern ODBC_CONFIG Odbc_Config` declaration is inside the `#endif` scope — only `fileread.cpp` uses it for both builds via the definition at line 1234.

---

## Client vs. Server (`#ifdef _W_SERVER`)

- All of `SQLDATA_BASE`, `ACCOUNTDB`, `CLANDB` class bodies and the DLL loading code in `DllServer.cpp` are guarded by `#ifdef _W_SERVER`.
- The client build compiles stub implementations of all `bSql_*`, `bClan_*`, `b_IPRecord*`, `b_PushLogItemQue`, `b_PushLogEventQue` functions that immediately return `TRUE`. (`DllServer.cpp:2659–2888`).
- `Gamesql.h` includes `ODBC_CONFIG` struct outside `#ifdef _W_SERVER` (line 132) because `fileread.cpp` references it for both builds when parsing `hotuk_server.ini`. The `extern ACCOUNTDB` and `extern CLANDB` declarations are inside `#ifdef _W_SERVER`.
- `record.cpp` is compiled for both client and server. The client uses `MakeRecordData`, `SendRecordDataToServer`, `RecvRecordDataFromServer`. The server uses `RecvRecordDataFromClient`, `SendRecordDataToClient`, `InsertCharData`, `DeleteCharData`.

---

## Open Questions (Unresolved)

- **`SodDb` vs `SoD2DB` distinction**: Resolved — see `SodDb` row in the database table and the D10 note above.
- **`SQL.DLL` and `Clan.DLL` source absent — schemas inferred from `GetProcAddress` imports only.**  
  Source for `SQL.DLL` and `Clan.DLL` is confirmed absent from the repository (no `.cpp`/`.h` file defines any of the imported function names).  The best available evidence is the complete list of `GetProcAddress` calls in `src/server/DllServer.cpp:347–421`:

  **`Clan.DLL`** (`LoadLibrary("Clan")`, `DllServer.cpp:350`):

  | Exported function | C++ typedef | Inferred purpose |
  |-------------------|-------------|-----------------|
  | `GetTicket` | `LPFN_GetTicket` | Allocate a clan ticket number |
  | `ClanUserTicKet` *(capital K)* | `LPFN_ClanUserTicket` | Record a single clan ticket transaction |
  | `ClanUserTicKets` | `LPFN_ClanUserTicKets` | Record clan ticket with class/level info (extended) |
  | `ClanPointInsert` | `LPFN_ClanPointInsert` | Insert clan points for a user |
  | `ClanUserMarkNum` | `LPFN_ClanUserMarkNum` | Look up a clan mark number by user/char name |

  **`SQL.DLL`** (`LoadLibrary("SQL")`, `DllServer.cpp:359`):

  | Exported function | C++ typedef | Inferred purpose |
  |-------------------|-------------|-----------------|
  | `SQLLogon` | `LPFN_SQLLogon` | Billing login (subscription/GP code lookup in `BillingDb`) |
  | `SQLLogout` | `LPFN_SQLLogout` | Billing logout (usage time recording) |
  | `EventSQLLogon` | `LPFN_EventSQLLogon` | Event-billing login variant |
  | `EventSQLLogout` | `LPFN_EventSQLLogout` | Event-billing logout (returns new GP code) |
  | `CharLog` | `LPFN_CharLog` | Character creation/deletion/logout record → `GameLogDB` |
  | `GameLog` | `LPFN_GameLog` | Game session log → `GameLogDB` |
  | `CharRecordLog` | `LPFN_CharRecordLog` | Character log with 64-bit EXP → `GameLogDB` |
  | `UserUseTime` | `LPFN_UserUseTime` | Update player usage time |
  | `PCUseTime` | `LPFN_PCUseTime` | PC-bang time billing |
  | `SetGameUser` | `LPFN_SetGameUser` | Register a player in the billing user table |
  | `GetGPCode` | `LPFN_GetGPCode` | Decode GP code string to type (day/time/free/portal) |
  | `PCUse` | `LPFN_PCUse` | PC-bang usage record → `PCRoom` |
  | `PCSearchReserv` | `LPFN_PCSearchReserv` | PC-bang seat reservation check |
  | `ChangeUseridGPCodeGame` | `LPFN_ChangeUseridGPCodeGame` | Update billing GP code mid-session |
  | `PCRNoReservProduct` | `LPFN_PCRNoReservProduct` | Reserve a PC-bang product by room number |
  | `SetAllGameUser` | `LPFN_SetAllGameUser` | Bulk set all online users in billing DB at startup |
  | `ServerDown` | `LPFN_ServerDown` | Notify billing DB of server shutdown |
  | `ServerExit` | `LPFN_ServerExit` | Notify billing DB of clean exit |
  | `LogITEMRecord` | `LPFN_LogITEMRecord` | Single item transaction log → `ItemLogDB` |
  | `LogITEMTradeRecord` | `LPFN_LogITEMTradeRecord` | Trade item transaction log → `ItemLogDB` |
  | `LogITEMPostRecord` | `LPFN_LogITEMPostRecord` | Mail/gift item transaction log → `ItemLogDB` |
  | `IPRecord` | `LPFN_IPRecord` | PC-bang IP address record |
  | `IPRecordTime` | `LPFN_IPRecordTime` | PC-bang IP record with timestamp |
  | `WithSOD2RecordRanks` | `LPFN_WithSODRecordRanks` | SoD dungeon ranking insert → `SoD2DB` (note: pointer named `WithSODRecordRanks` but `GetProcAddress` string is `"WithSOD2RecordRanks"`, `DllServer.cpp:392`) |
  | `UserStar` | `LPFN_UserStar` | Set star-point count for a user |
  | `UserStarRecord` | `LPFN_UserStarRecord` | Star-point record with character info |
  | `Contribution` | `LPFN_Contribution` | Clan contribution/donation record |
  | `ClanMoney` | `LPFN_ClanMoney` | Clan treasury transaction record |
  | `EventJoin` | `LPFN_EventJoin` | Event participation record |
  | `SiegeMoney` | `LPFN_SiegeMoney` | Bless Castle siege economy record |
  | `SiegeMoneyTax` | `LPFN_SiegeMoneyTax` | Bless Castle tax distribution record |
  | `PollRecord` | `LPFN_PollRecord` | Public poll result record |

  **`URSLogin.DLL`** (`LoadLibrary("URSLogin")`, `DllServer.cpp:408`): `URSLoginIP`, `URSLogoutIP`, `URSLogoutIPBlock`, `Expined`.

  **`ExpGameTime.DLL`** (`LoadLibrary("ExpGameTime")`, `DllServer.cpp:419`): `GetExpGameTime`.

  All function-pointer typedefs are in `DllServer.cpp:195–261`.  Exact table schemas for `BillingDb`, `GameLogDB`, `ItemLogDB`, `LogDB`, `PCRoom`, `PCRoomLog` cannot be determined without the DLL source — the above function names are the best available schema evidence and should be treated as **inferred/impossible-to-fully-confirm**.

---

## Cross-References

- [`../web/webserver-billing.md`](../web/webserver-billing.md) — PHP clan endpoints, `ISAOCHECK` HTTP client, `ClanDB`/`SodDb` usage from PHP, `PTClassPortal`, registry keys for external DLL credentials.
- [`../../docs/gameplay/character-system.md`](../../docs/gameplay/character-system.md) — `smCHAR_INFO` structure that is the main payload in `TRANS_RECORD_DATA`.
- [`../../docs/systems/anticheat-and-security.md`](../../docs/systems/anticheat-and-security.md) — `RecordHackLogFile()`, character data validation in `RecvRecordDataFromClient`, `CheckRecordDataItem()`.
- [`../../docs/systems/record-replay.md`](../../docs/systems/record-replay.md) — detailed breakdown of record/save packet flow, `srRECORD_DEFAULT_SIZE`, `srRECORD_MEMORY_SIZE`.
- `src/server/OnSever.cpp` — login thread, `rsPLAYINFO` billing fields (`szGPCode`, `DisuseDay`, `UsePeriod`, `dwPeriodTime`, `Bl_RNo`, `GpCode`, `szGuid`).
- `src/shared/NetType.h:23` — `USE_NEW_SQLFUNCTIONS` preprocessor flag.
- `src/shared/smPacket.h:944` — `srRECORD_DEFAULT_SIZE = 16384`, `srRECORD_MEMORY_SIZE = 24576`.
