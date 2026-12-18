# Web Server, Portal & Billing

## Purpose

This document covers the **web stack** that supports the Priston Tale (Classic) game: the
bundled XAMPP web server (`bin/WebServer`), the **PHP clan/account endpoints** that the game
talks to over HTTP, the C++ **WebDB client** (`src/TJBOY/isaocheck`) that issues those HTTP
requests, and the **billing/portal** concepts. The single most important fact for a maintainer:
**almost everything under `bin/WebServer` is stock XAMPP boilerplate.** The only game-specific
artifacts are `htdocs/clanfiles/` (PHP scripts + clan-mark BMPs) and the wiring that points the
C++ `ISAOCHECK` class at a "clan server" host. The PHP scripts talk to **Microsoft SQL Server**
(`sqlsrv_*` / `clandb`, `soddb`), *not* to the MySQL that ships with XAMPP. The actual
account/billing/portal databases (`PTClassPortal`, `BillingDb`, `accountdb`) are SQL Server `.mdf`
files consumed by the **dedicated game server** over ODBC (`src/server/gameSQL.cpp`), which is the
subject of the sibling doc [`../server/database-and-sql.md`](../server/database-and-sql.md).

> NOTE (verified 2026-06): `docs/server/database-and-sql.md` is **not yet present on disk**.
> Treat the cross-link as the intended location for the SQL/ODBC layer documentation; the
> billing/portal *table* schemas referenced below ultimately belong there.

---

## Key files

| Path | Role |
|------|------|
| `bin/WebServer/` | Stock **XAMPP 5.5.28-0 (Windows)** install (Apache/MySQL/PHP/Perl/Tomcat/FileZilla/Mercury). Almost all boilerplate. |
| `bin/WebServer/properties.ini` | XAMPP install metadata (paths point at `D:\MyProjects\GameDev\Pristontale\PublicSource\bin\WebServer`). Apache port 80/443, MySQL 3306. Boilerplate. |
| `bin/WebServer/htdocs/index.php` | XAMPP redirect stub to `/xampp/`. **Boilerplate, not game code.** |
| `bin/WebServer/cgi-bin/*.cgi`, `*.pl` | XAMPP Perl CGI samples (`printenv.pl`, `perltest.cgi`, `cgi.cgi`). **Boilerplate.** |
| `bin/WebServer/htdocs/phpinfo.php` | XAMPP `phpinfo()` dump. **Boilerplate** (useful only to confirm the `php_sqlsrv` extension is loaded). |
| `bin/WebServer/htdocs/clanfiles/` | **Game-specific.** The clan web API + clan-mark image store. |
| `bin/WebServer/htdocs/clanfiles/ServerMain/settings.php` | SQL Server DSN/credentials for the clan PHP endpoints (`localhost\CLASSICPT`, `c8master`/`c8master`). |
| `bin/WebServer/htdocs/clanfiles/ServerMain/*.php` | The clan HTTP endpoints (member list, kick, leave, sub-chief, SoD score, etc.). |
| `bin/WebServer/htdocs/clanfiles/Clan/claninsert.php` | Clan-creation endpoint. |
| `bin/WebServer/htdocs/clanfiles/ClanContent/*.bmp` | 1476 clan-mark/emblem bitmaps (verified count), named by numeric image id (`1000000000.bmp`...). |
| `src/game/social/clan/services/isaocheck.cpp` / `.h` | **C++ WebDB HTTP client** (`ISAOCHECK` class). Builds `http://host/...php?...` URLs, fetches via WinINet, parses `Code=`/`CName=` responses. |
| `src/game/social/clan/services/auth.cpp` / `auth.h` | **WebDB request queue/thread** (`WebDB_Thread`). Maps `AUTH_QUE_CMD_*` commands to `ISAOCHECK` method calls; holds `web_DBip0/1`, `nClanTicket`. |
| `src/TJBOY/clanmenu/` | Client-side clan UI (`tjclan`, `cE_*`) that enqueues WebDB commands. |
| `src/app/config/fileread.cpp:2561` | Server `.ini` parser for `*CLAN_SERVER` -> `TransServerList` (`ClanServerCount++` at `:2591`). |
| `src/network/dispatch/netplay.cpp:2605`,`:2618` | Client receives `smTRANSCODE_SERVER_INFO` (`:2605`), then calls `web_DB_ip_port_init(...)` (`:2618`) with clan-server IP/port/ticket. |
| `bin/Server/hotuk_server.ini` | Dedicated-server config: `*CLAN_SERVER`, `*ODBC_NAME/ACCOUNT/PASSWORD`, commented `*DISP_BILLING_GMT`. |
| `bin/Client/pristontale.reg` | `HKLM\SOFTWARE\PristonTale\GameServer` registry: `BillingDbIP/ID/Pwd/Name`, `LogDbIP/...`, `GameLogDB`. |
| `bin/Database/DATA/*.mdf` | SQL Server data files: `PTClassPortal`, `BillingDb`, `BillingLogDb`, `ClanDB`, `SodDb`, `SoD2DB`, `accountdb`, `PCRoom`, `PCRoomLog`, `GameLogDB`, `ItemLogDB`, `LogDB`. |
| `bin/Server/Clan.dll`, `bin/Server/PristonSQLDll.dll` | Prebuilt server-side helper DLLs. `PristonSQLDll` source is `src/server/gameSQL.cpp`. `Clan.dll` source not in tree, but bypassed when `USE_NEW_SQLFUNCTIONS` is defined (see below). |
| `src/server/gameSQL.cpp`, `src/server/Gamesql.h` | Server ODBC layer (`SQLDATA_BASE`, `ACCOUNTDB`, `CLANDB`, `ODBC_CONFIG`). Connects to SQL Server. See sibling SQL doc. |
| `DllServer.cpp` (removed in 2026-12; the original is `PTClassic/src/Server/DllServer.cpp`) | Dispatches clan ticket events to either `Clan.dll` (old path) or `sqlClanDb` (`CLANDB` from `gameSQL.cpp`) based on `#ifdef USE_NEW_SQLFUNCTIONS`. |
| `src/app/config/NetType.h:23` | `#define USE_NEW_SQLFUNCTIONS` — **active in this build**, routes clan SQL through `gameSQL.cpp` CLANDB, bypassing `Clan.dll`. |
| `src/server/OnSever.cpp:29403` | `Record_BillingLogFile()` — server-side per-day billing log writer (`LogFile\(Billing)M-D.log`). Prototype at `:1049`, called at `:10946` and `:10971`. |

Boilerplate directories you can ignore entirely: `apache/`, `php/`, `perl/`, `tomcat/`, `mysql`
(referenced by `.bat`s), `licenses/`, `webalizer/`, `mailtodisk/`, `Mercury32`, `FileZilla`,
`webdav/`, `anonymous/`, `security/`, `install/`, `contrib/`, `img/`, `locale/`, all `*.bat`,
`xampp-control.*`, `service.exe`, `uninstall.*`.

---

## High-level architecture / data flow

There are **two distinct "billing/web" planes** in this codebase. Do not conflate them.

### Plane A — Clan web API (PHP over HTTP), the focus of this doc

```
 Game CLIENT (game.exe)                      "Clan server" host (XAMPP+PHP)        MS SQL Server
 ─────────────────────                       ─────────────────────────────        ─────────────
 clan menu UI (src/TJBOY/clanmenu)
        │  enqueue AUTH_QUE_CMD_*
        ▼
 WebDB_Thread (auth.cpp)
        │  iCheck.<method>(...)
        ▼
 ISAOCHECK (isaocheck.cpp)
   sprintf("http://%s:%d/clanfiles/...php?...")
   InternetOpenUrl + InternetReadFile  ──HTTP GET──►  Apache → PHP script
                                                          │ sqlsrv_query(...)
                                                          ▼
                                                      settings.php → localhost\CLASSICPT
                                                          │                     ──ODBC──►  clandb / soddb
   parse "Code=N", "CName=...", ...  ◄──text body──   print("Code=N\r...")
```

* The C++ side is **client code** (lives in `HoBaram/HoLogin.cpp` startup path, runs at the
  character-select screen). The dedicated server is *not* the HTTP client here; the **game client
  itself** issues the clan HTTP requests.
* The "clan server" IP/port are pushed from the game server to the client inside the
  `smTRANSCODE_SERVER_INFO` packet (`*CLAN_SERVER` ini entry), then handed to
  `web_DB_ip_port_init()`.

### Plane B — Account / Billing / Portal (SQL Server over ODBC)

* The **dedicated server** (`ServerRelease.exe`) connects directly to SQL Server via
  `src/server/gameSQL.cpp` (`SQLDriverConnect` with `DRIVER={SQL Server}`), using the
  `BillingDb*`/`LogDb*` registry values and `*ODBC_*` ini keys.
* Databases: `accountdb` (login), `BillingDb` + `BillingLogDb` (paid-time/PC-room billing),
  `PTClassPortal` (website/portal account data), `PCRoom`/`PCRoomLog` (Korean PC-bang billing),
  `GameLogDB`/`ItemLogDB`/`LogDB` (audit). These are the SQL-doc's domain; here we only note how
  they relate.
* There is **also** a legacy ISAO-style HTTP billing path inside `isaocheck.cpp`
  (`login.php`, `LoginCheck.php`, `InsertUser.php`, `Login_End.php`) — see
  "Legacy ISAO billing" below. It is **dead/unused** in this build (no callers found in `src/`).

---

## The PHP clan API (`bin/WebServer/htdocs/clanfiles`)

### `ServerMain/settings.php` — the DB handle

```php
$server = "localhost\CLASSICPT";   // SQL Server named instance
$UID = 'c8master'; $PWD = 'c8master';
$dbconn = sqlsrv_connect($server, array('UID'=>$UID,'PWD'=>$PWD,'CharacterSet'=>'UTF-8'));
```

Every endpoint does `include 'settings.php';` (except `Clan/claninsert.php`, which inlines the same
credentials). **Uses `sqlsrv_*` (Microsoft `php_sqlsrv` driver) — SQL Server, not MySQL.** The
database queried is `clandb` (clan tables) and `soddb`/`soddb.dbo.sod2*` (Siege-of-Destruction
scoring). The XAMPP-bundled MySQL on port 3306 is unrelated and unused by the game.

### Endpoint catalogue

Each script reads HTTP `GET`/`POST` params, runs SQL, and prints a flat
`Key=Value` body terminated by `\r` (`chr(13)`, the PHP `$CR`). Some use `|` (`chr(124)`, `$CR2`)
as separator (`sod2info.php` line 4). The C++ client parses these with substring search
(`strstr(buf,"Code=")`).

| PHP file (under `clanfiles/`) | Method/verb | Inputs (GET unless noted) | Reads/writes | Returns |
|---|---|---|---|---|
| `ServerMain/isClanMember.php` | GET | `userid,gserver,chname` | `clandb.dbo.UL`, `clandb.dbo.CL` (rank via `Cpoint` ORDER BY DESC) | `Code=1` (member), `Code=2` (leader), `Code=5` (sub-chief), `Code=0` (not in clan), plus `CName,CNote,CZang,CSubChip,CMCnt,CIMG,CRegiD,CLimitD,CPFlag,CKFlag,CMoney,CNFlag,CSec=60`. Sets `default_charset=EUC-KR`. |
| `ServerMain/GetAllMyClanMember.php` | GET | `gserver,userid,chname` | `UL`,`CL` | `Code=1`,`CClanName=`,`CClanZang=`, then `CMem=<name>` per member |
| `Clan/claninsert.php` | GET | `userid,gserver,chname,clName,chtype,lv,ticket` | validates `CT.SNo` ticket; inserts into `CL` + `UL`; bumps `LI.IMG` (next clan-mark id) | `Code=1`,`CMoney=500000` (creation cost) or `Code=2/3/101/102/103` |
| `ServerMain/clanInsertClanWon.php` | GET | `chname,gserver,clName,userid,clwon,clwonUserid,lv,chtype,chlv,chipflag` | adds member to `UL`, bumps `CL.MemCnt` (cap 100) | `Code=1/0/2/100` |
| `ServerMain/clanRemove.php` | GET | `chname,gserver,clName,userid` | leader-only; deletes `CL`+`UL` rows for clan | `Code=1/0/100` |
| `ServerMain/ClanWonRelease.php` | GET | `userid,gserver,chname,clName,clwon1,ticket` | kick member; `MemCnt--`, delete `UL` row (refuses if target is `ClanZang`) | `Code=1/0/4/100` |
| `ServerMain/clanWonSelfLeave.php` | GET | `clName,gserver,userid,chname` | self-leave; `MemCnt--`, delete own `UL` row (refuses if leader) | `Code=1/0/4/100` |
| `ServerMain/clanChipChange.php` | GET | `chname,gserver,clName` | transfer leadership: `CL.ClanZang/UserID = chname` | `Code=1/0/100` |
| `ServerMain/ClanSubChipUpdate.php` | GET | `chname,gserver` | clear all `Permi` in clan, set `Permi=2` for chname (appoint sub-chief) | `Code=1/100` |
| `ServerMain/ClanSubChipRelease.php` | **POST** | `chname,gserver` | `Permi=0` (release sub-chief) | `Code=1/100` |
| `ServerMain/isCheckClanJang.php` | GET | `userid,gserver` (+`ticket`) | does `userid` already lead a clan? | `Code=1/0` |
| `ServerMain/isCheckClanName.php` | GET | `ClName,gserver` (+`ticket`) | clan-name uniqueness | `Code=1/0` |
| `ServerMain/isCheckClanNum.php` | GET | `num` (+`ticket`) | clan by mark id `MIconCnt` | `Code=1`,`CName=`,`CNote=` |
| `ServerMain/isCheckClanWon.php` | GET | `gserver,clwon` | (stub — no SQL) | `Code=100` if either param empty, else `Code=1` (always success) |
| `ServerMain/isKFlag.php` | GET | `chName` (+more) | does char have a clan? | `Code=1/0` |
| `ServerMain/isPFlag.php` | GET | `chName` (+more) | does char have a clan? | `Code=1/0` |
| `ServerMain/sod2.php` | GET | `SNo` | aggregates `soddb.dbo.sod2record<yyMM>` into `sod2clan<yyMM>`, updates `CL.Cpoint`/`RegiDate` for winning clan | `"Bellatra"` on success |
| `ServerMain/sod2info.php` | GET | `userid,gserver,chname,index` | clan SoD ranking page (`index=1` Karina page, `index=3` highscore list) | `Code=`...`\|`-separated (`$CR2`) values; uses `Cpoint DESC` |

> GOTCHA: there are **case/name mismatches** between the C++ URL and the file on disk.
> The C++ builds `clanfiles/Clan/clanInsert.php` (capital I) but the on-disk file is
> `Clan/claninsert.php` (lowercase). Similarly `clanWonRelease.php` vs `ClanWonRelease.php`,
> `isCheckClanwon.php` vs `isCheckClanWon.php`, `isKflag.php` vs `isKFlag.php`. On
> case-insensitive Windows/IIS this works; on a case-sensitive host these will 404. This is a
> real portability bug.

### `clandb` schema as used by the PHP (inferred from queries)

| Table | Columns referenced | Meaning |
|---|---|---|
| `clandb.dbo.CL` | `IDX, ClanName, UserID, ClanZang, MemCnt, Note, MIconCnt, RegiDate, LimitDate, DelActive, PFlag, KFlag, Flag, NoteCnt, Cpoint, CWin, CFail, ClanMoney, CNFlag, SiegeMoney` | one row per clan. `ClanZang`=leader char name; `MIconCnt`=clan-mark image id; `Cpoint`=siege points; `ClanMoney`; `LimitDate`= clan expiry (creation date +20 years per `claninsert.php`). `RegiDate` is REUSED by `sod2.php` to store the last siege timestamp. |
| `clandb.dbo.UL` | `IDX, userid, ChName, ClanName, ChType, ChLv, Permi, JoinDate, DelActive, PFlag, KFlag, MIconCnt` | one row per member. `Permi=2` => sub-chief. `Permi=0` => regular member. `MIconCnt` is synced from `CL.MIconCnt` on each `isClanMember` call (`isClanMember.php:167`). |
| `clandb.dbo.CT` | `SNo, ChName, UserID, IP, ServerName` | clan ticket / authorization (`SNo` compared to `ticket` in `claninsert.php`). Inserted by game server `CLANDB::ClanUserTicket(gubun=0)` (`gameSQL.cpp:510`); deleted by `CLANDB::ClanUserTicket(gubun>0)` (`gameSQL.cpp:504`). Random 1–999 range (`GetTicket()` at `gameSQL.cpp:463`). |
| `clandb.dbo.LI` | `ID, IMG` | next-available clan-mark image id allocator (`ID=1` row holds running `IMG`). Base value `1000000000`; BMPs stored as `htdocs/clanfiles/ClanContent/<IMG>.bmp`. |
| `soddb.dbo.sod2record<yyMM>` | `charname, Point, RegistDay, SNo` | per-character siege score, monthly rotating table (e.g. `sod2record2601` for January 2026). `SNo` is the siege session number used by `sod2.php`. |
| `soddb.dbo.sod2clan<yyMM>` | `ChName, Point, RegistDay, ClanName` | aggregated per-clan siege score, monthly table (e.g. `sod2clan2601`). Populated by `INSERT INTO soddb.dbo.sod2clan<yymm> SELECT ... FROM clandb.dbo.ul JOIN soddb.dbo.sod2record<yymm>`. |

#### `accountdb` (from `gameSQL.cpp:174` ODBC path, server-only)

Sharded by first character of userid. Tables: `[A-Z]GameUser` (one per letter), `[0GameUser]`
(digits), `[9GameUser]` (other). The actual query (`gameSQL.cpp:222`) is:
`SELECT * FROM %sGameUser WHERE userid='%s'`. Bind positions from `ACCOUNTDB::LogOn()`:

| Column position | Name (inferred) | Type | Meaning |
|---|---|---|---|
| 2 | password | `SQL_C_CHAR[9]` | 8-char password (null-terminated), compared with `lstrcmpi` (case-insensitive) |
| 11 | sell | `SQL_C_UTINYINT` | `1` = beta tester / permitted user; checked only when `Odbc_Config.CloseAccount` is set |
| 12 | block | `SQL_C_UTINYINT` | Non-zero = account blocked; immediate login rejection |

Return codes from `LogOn()` (`gameSQL.cpp:174`): `TRUE(1)` = OK, `-1` = user not found,
`-2` = wrong password, `-3` = no permission (sell≠1 when `CloseAccount` set) or blocked.

> SECURITY (for an LLM fixing bugs): every PHP endpoint **interpolates GET params directly into
> SQL** (`WHERE ChName='$chname'`). `filter_input_array(... FILTER_SANITIZE_STRING)` is applied
> in only a few (`claninsert.php`, `isClanMember.php`, `ClanWonRelease.php`); most have **no
> SQL-injection protection**. Several also have logic bugs (see "PHP bugs" section below).

---

## C++ WebDB client: `ISAOCHECK` (`src/game/social/clan/services/isaocheck.cpp`)

Despite the name (originally "ISAO" — the Japanese billing/auth provider Priston Tale used), this
class is the **generic HTTP-to-WebDB bridge**. It is client-only (`wininet`/`Winsock`).

### Class members (`isaocheck.h:67`)

| Field | Type | Meaning |
|---|---|---|
| `iCheckFlag` | `int` | enable flag (`init(1,…)`). |
| `iTimeOut` | `int` | per-request timeout seconds. Assigned by `init(iCheckON,iTimeOUT)` at `isaocheck.cpp:227`; set to **5** by `iCheck.init(1,5)` in `web_DB_start` (`auth.cpp:3710`). NOTE: consumed only in legacy Winsock path (commented out) and `IsaoCheck_GameExit` URL string (`:1119`). The **active WinINet path sets no explicit timeout** — relies on WinINet defaults. |
| `hostPORT`, `hostName[64]` | `int`,`char[]` | primary "clan server" host. |
| `hostPORT1`, `hostName1[64]` | | secondary "image server" host (clan-mark BMP downloads). |
| `HSsu`, `fileDATA_HS[30]` | `int`,`char*` | hex-string chunks for binary clan-image upload (2048 binary -> 4096 hex chars). |

### Transport methods

| Method | Location | Behavior |
|---|---|---|
| `init()`, `init(iCheckON,iTimeOUT)` | `isaocheck.cpp:196,224` | reset flags/timeout. |
| `init_HostName_Port(host,port)` / `_Port1` | `:202,215` | set `hostName/hostPORT` (and `…1`). |
| `connect_WEBdb(write,read)` | **`:253` (active)** | `write` is already a full URL. Uses WinINet: `InternetOpen` → `InternetOpenUrl(write)` → `HttpQueryInfo(CONTENT_LENGTH)` → `InternetReadFile(read)`. Returns `ISAO_ERR_*`. A second raw-Winsock implementation exists at `:380` but is **`/* commented out */`**. |
| `connect_WEBdb_1` | `:318` | secondary-host variant (used by `makeClan`). |
| `connect_WEBdb_BINARY(write,read,*size)` | `:628` | binary download (clan-mark BMP) from image host. |
| `connect_WEBdb_NOTICE` | `:2249` | clan-notice fetch variant. |
| `GetHttpRequest(url,buf,max,*len)` | free fn `:123` | underlying WinINet `InternetOpenUrl`+`InternetReadFile` helper. |
| `chk_readbuffer(cmd,readbuf,*reject)` | `:915` | `strstr(readbuf, cmd)` then `sscanf("%d")` → returns integer after e.g. `"Code="`. Returns `ISAO_ERR_NONE_REEJCT` if `cmd` not found. |
| `chk_readStrBuf(cmd,readbuf,retBuf)` | `:940` | same but `sscanf("%s")` for string values (e.g. `CName=`). |

### Endpoint methods — every URL the client can hit

All clan calls go to `http://<hostName>:<hostPORT>/clanfiles/...` (port from `web_DB_ip_port_init`).
`nClanTicket` (global `int`, declared `isaocheck.cpp:42`, defined `auth.cpp:3610`) is appended as
`&ticket=`; inside the 5-arg `web_DB_ip_port_init(...,int ticket)` (`auth.cpp:3624`), under
`#ifdef __CLANSERVER__` it is hard-forced to `9999` (`auth.cpp:3632`), else it takes the
per-session `ticket` from the server (`auth.cpp:3634`). Note `AppointSubChip`/`ReleaseSubChip`
additionally **hard-code `9999`** in their URL regardless of `nClanTicket`
(`isaocheck.cpp:2731,2817`).

| C++ method (`ISAOCHECK::`) | Line | URL built | PHP target |
|---|---|---|---|
| `isCheckClanJang(id,gserver)` | `1202` | `…/clanfiles/ServerMain/isCheckClanJang.php?userid=&gserver=&ticket=` | isCheckClanJang.php |
| `isCheckClanName(name,gserver)` | `1305` | `…/ServerMain/isCheckClanName.php?ClName=&gserver=&ticket=` | isCheckClanName.php |
| `ReadClanInfo(clanNum,buf)` | `1404` | `…/ServerMain/isCheckClanNum.php?num=&ticket=` | isCheckClanNum.php |
| `isCheckClanMember(server,user)` | `1488` | `…/ServerMain/isCheckClanwon.php?gserver=&clwon=` | isCheckClanWon.php |
| `isClanMember(id,gserver,cha,buf)` | `1568` | `…/ServerMain/isClanMember.php?userid=&gserver=&chname=&ticket=` | isClanMember.php |
| `joinClanMember(…)` | `1685` | `…/ServerMain/clanInsertClanWon.php?userid=&gserver=&chname=&clName=&clwon=&clwonUserid=&lv=&ticket=&chtype=&chlv=&chipflag=…` | clanInsertClanWon.php |
| `makeClan(…)` | `1787` | `…/clanfiles/Clan/clanInsert.php?userid=&gserver=&chname=&clName=&expl=&ticket=&chtype=&lv=` (via `connect_WEBdb_1`, using `hostPORT`) | Clan/claninsert.php |
| `read_ClanData(id,gserver,cha,buf)` | `2018` | `…/ServerMain/GetAllMyClanMember.php?userid=&gserver=&chname=&ticket=` | GetAllMyClanMember.php |
| `BreakUPClan(…)` | `2129` | `…/ServerMain/clanRemove.php?userid=&gserver=&chname=&clName=&ticket=` | clanRemove.php |
| `Banishiment(…)` | `2610` | `…/ServerMain/clanWonRelease.php?userid=&gserver=&chname=&clName=&<clwon1>&ticket=` | ClanWonRelease.php |
| `AppointSubChip(gserver,clanwon)` | `2723` | `…/ServerMain/ClanSubChipUpdate.php?chname=&gserver=&ticket=9999` | ClanSubChipUpdate.php |
| `ReleaseSubChip(gserver,clanwon)` | `2808` | `…/ServerMain/ClanSubChipRelease.php?chname=&gserver=&ticket=9999` | ClanSubChipRelease.php |
| `LeaveClan(clanname,cha,gserver)` | `2893` | `…/ServerMain/clanChipChange.php?chname=&gserver=&clName=&ticket=` | clanChipChange.php (leadership transfer) |
| `Secession(…)` | `2995` | `…/ServerMain/clanWonSelfLeave.php?userid=&gserver=&chname=&clName=&ticket=` | clanWonSelfLeave.php |
| `isKPFlag(…)` | `3090` | `…/ServerMain/isKflag.php?userid=&clName=&chName=&gserver=&KFlag=&Gubun=&ticket=` | isKFlag.php |
| `isPFlag(…)` | `3174` | `…/ServerMain/isPFlag.php?userid=&clName=&chName=&gserver=&PFlag=&Gubun=&ticket=` | isPFlag.php |
| `read_sod2(usid,cha,gserver,index,buf)` | `4085` | `…/ServerMain/sod2info.php?userid=&chname=&gserver=&index=` (uses `GetHttpRequest` with 65536-byte buffer) | sod2info.php |
| `WarhouseRight`, `updateFlag`, `read_ClanName`, `write_ClanImageFile`, `WEBdb_Exam` | `3263,3343,1923,3924,4055` | point at `http://%s/tjboyh/*.php` (`clan_WarehouseRight.php`, `updateFlag.php`, `clan_readClanName.php`, `clan_insertClanImage.php`, `ktj_login.php`) — **no port appended, uses `hostName` without port**. | **No matching PHP under `htdocs/`** — `tjboyh/` endpoints are absent from this source drop and appear legacy/unused. |
| `read_ClanImage`, `read_ClanImage2` | `3562,3682` | binary download from `hostName1` (image server) | clan-mark BMP → `bin/Client/image/clanImage` (SAVE_DIR per `isaocheck.h:7`). |

> MAGIC NUMBERS: `BUF_LEN 4096` (`isaocheck.cpp:39`); `read_sod2` / `read_ClanImage2` use
> `65536` byte buffers (`isaocheck.cpp:4092,3699`). `nClanTicket` default `0`; hard-coded
> `9999` for `AppointSubChip`/`ReleaseSubChip` and `__CLANSERVER__` build. Clan member cap
> `100` (PHP `clanInsertClanWon.php`). Clan-creation grant `CMoney=500000` (PHP). `CSec=60`
> (re-poll interval, in `isClanMember.php` response). Image-id base `1000000000`
> (`claninsert.php`). `ERROR_CLAN_SERVER_NONE = 100` (`HoLogin.h:52`).

### Legacy ISAO billing path (dead in this build)

`isaocheck.cpp` also contains an account/billing HTTP flow:

* `IsaoCheck(id,pass,ipaddr,StartTime)` `:981` → `http://%s/login.php?UserID=&PassWord=` `:991`,
  then `LoginCheck.php?UserID=&StartTime=` `:1032`, and `InsertUser.php?...` `:1049` on a missing
  account.
* `IsaoCheck_GameExit(...)` `:1108` → `Login_End.php?UserID=&IP=&EndTime=&UseTime=` `:1119`
  (records session length — i.e. **time-based billing**). NOTE: `iTimeOut` is embedded in the URL
  here as `EndTime` — this is the only place `iTimeOut` is actually consumed.

These `login.php`/`LoginCheck.php`/`InsertUser.php`/`Login_End.php` files **do not exist** in
`bin/WebServer/htdocs`, and **no caller** of `ISAOCHECK::IsaoCheck*`/`UserLogin`/`LoginCheck`
exists anywhere in `src/`. The Korean SQL-Server billing path (Plane B) superseded this
Japanese-ISAO HTTP path. Mark as **legacy/unused**.

---

## PHP bugs (verified in source)

* **`sod2info.php:51`** — `elseif ($ClanSubChief = 2)` is an **assignment**, not a comparison (`==`).
  This always evaluates true (PHP assigns `2` and then casts to bool), so the sub-chief branch
  is taken every time for members of the top-ranked clan, skipping the `else` branch.
* **`clanWonSelfLeave.php:50`** — `WHERE ClanName='$clname'` references `$clname` (lowercase L)
  but the variable holding the clan name is `$clName` (capital N). On case-sensitive PHP (Linux),
  `$clname` is undefined/empty, so the `UPDATE clandb.dbo.CL SET MemCnt=...` query matches no rows
  and the member count is never decremented on self-leave.
* **SQL injection** — most endpoints interpolate GET/POST params directly into queries
  (`WHERE ChName='$chname'`). Only `isClanMember.php`, `claninsert.php`, and `ClanWonRelease.php`
  apply `FILTER_SANITIZE_STRING`. All others are vulnerable on case-sensitive/non-Windows hosts.

---

## Request queue & threading: `WebDB_Thread` (`src/game/social/clan/services/auth.cpp`)

The clan UI must not block the render loop, so HTTP calls are dispatched through an async queue.

* **`enum AUTH_QUE_CMD_*`** (`auth.h:19-57`): one command per clan operation —
  `AUTH_QUE_CMD_isClanMember`, `_CL_MAKE`, `_CL_MEMBER_MAKE`, `_ReadClan`, `_BreakUP`,
  `_Banishiment`, `_WarhouseR`, `_updateFlag`, `_Secession`, `_MarkREAD`, `_isCheckClanJang`,
  `_isCheckClanName`, `_isPFlag`, `_ReadClanInfo`, `_MarkREAD2`, `_Updatcldata`, `_ReadNotice`,
  `_LeaveClan`, `_isKPFlag`, `_AppointSubChip`, `_ReleaseSubChip`, `_GetWavFile`, `_SOD2`,
  `_isCheckClanMember`, `_ALLNUM`.
* **`AUTH_QUE`** struct (`auth.h:69-125`): holds `command`, `status`, `result`, and all
  payload fields (`id[64]`, `charId[64]`, `clanName[64]`, `ret_Buf[2048]`, `szSod2Buff[65536]`,
  etc.). Queue entries are doubly-linked (`pNext`/`pPrev`).
* For each command there is an `AUTH_proc_<X>` (issues request via `iCheck.<method>`) and an
  `AUTH_proc_<X>_Result` (parses `AUTH_que[q].ret_Buf` back into the UI). Dispatch is inside
  `WebDB.<...>` (`auth.cpp:1117`, `:1143`, etc.). The global instance is `WebDB` (a
  `WebDB_Thread`, `auth.h:361`) and `iCheck` (an `ISAOCHECK`, `isaocheck.h:195`).
* `web_DB_start()` (`auth.cpp:3640`) configures `iCheck` (`init(1,5)`, `init_HostName_Port(hostN0)`,
  `init_HostName_Port1(hostN1)`) and starts the thread. It uses `web_DBip0/web_DBport0` and
  `web_DBip1/web_DBport1` (globals at `auth.cpp:3606-3609`) — set by `web_DB_ip_port_init`.
  Hard-coded fallback IPs `211.39.144.157` (clan/data) and `211.39.144.158` (image) appear at
  `auth.cpp:3647-3648`, but the `web_DB_start()` no-arg overload **always** uses the configured
  `web_DBip0/1` values instead (`auth.cpp:3663`).
* **`bip_port_error`** (`:3673`): if any host/port is zero, the thread parks in `FLAG_WAIT` and clan
  features are disabled — surfaced to the player as `ERROR_CLAN_SERVER_NONE` (=100,
  `src/presentation/ui/login/HoLogin.h:52`), checked at `HoLogin.cpp:2169` / `:3410`.

### `web_DB_start` called from

`src/presentation/ui/login/HoLogin.cpp:534-535` (character-select screen initialization).

### Where the host/port come from (config flow)

1. **Server side**, `hotuk_server.ini:18` has `*CLAN_SERVER  <ip0> <port0> <ip1> <port1>` (default
   `localhost 8080 localhost 8080`). Korean ini key: `*클랜서버`. Parsed in
   `src/app/config/fileread.cpp:2560-2593` into `TransServerList.ServerInfo[cnt]` at index
   `cnt = ServerCount + ClanServerCount`, filling `szServerIp1/dwServerPort1` (ip0/port0) and
   `szServerIp2/dwServerPort2` (ip1/port1), then `ClanServerCount++`.
2. The server sends `TRANS_SERVER_LIST` to the client in the `smTRANSCODE_SERVER_INFO` packet.
3. **Client side**, `src/network/dispatch/netplay.cpp:2605` handles `smTRANSCODE_SERVER_INFO`. The struct
   `TRANS_SERVER_LIST` (`smPacket.h:2394`) has `ClanServerCount`, `ServerCount`, `ClanTicket`,
   and `ServerInfo[]`. If `ClanServerCount` is non-zero, the client reads
   `ServerInfo[ServerCount]` (the first clan-server entry) and calls
   `web_DB_ip_port_init(szServerIp1, dwServerPort1, szServerIp2, dwServerPort2, ClanTicket)`
   at `netplay.cpp:2617-2620`. The `ClanTicket` value stored in the packet is also present in
   the player's session as `lpPlayInfo->ClanTicketCode` on the server, set by
   `bClan_UserTicket()` in `DllServer.cpp:1860`.
4. `web_DB_start()` (`HoLogin.cpp:535`) then spins up the WebDB thread with those values.

> **IMPORTANT NOTE**: The client uses `ServerInfo[ServerCount]` as the clan-server index, NOT
> `ServerInfo[ServerCount + ClanServerCount - 1]`. This is an off-by-one risk: if
> `fileread.cpp` stores clan entries starting at index `ServerCount + ClanServerCount`, and the
> client reads back at index `ServerCount`, they match only when `ClanServerCount` was 0 before
> the entry was added (i.e., first clan-server entry sits immediately after the game servers).
> In practice with `hotuk_server.ini` having one `*GAME_SERVER` and one `*CLAN_SERVER`, this
> works out: `ServerCount=1`, clan entry is at `ServerInfo[1]`, client reads `ServerInfo[1]`.

> **`*CLAN_SERVER` in `hotuk_server.ini`** is the single source of truth for where the clan
> PHP/XAMPP server lives and which port Apache listens on for the game. To point clan features at
> a real host, edit `*CLAN_SERVER` and ensure that host runs the `clanfiles` PHP + SQL Server.

### `Clan.dll` vs. direct SQL (`USE_NEW_SQLFUNCTIONS`)

The server previously used a prebuilt `bin/Server/Clan.dll` (loaded via `LoadLibrary("Clan")` at
`DllServer.cpp:350`) for clan ticket operations (`GetTicket`, `ClanUserTicket`, etc.). The source
for `Clan.dll` is **not in this tree**.

However, `src/app/config/NetType.h:23` defines `#define USE_NEW_SQLFUNCTIONS`. When this is defined:
- `DllServer.cpp:2287-2302` dispatches `CLAN_USER_TICKET` events to `sqlClanDb.ClanUserTicKets()`
  (from `gameSQL.cpp`) instead of `BillSql.ClanUserTicKets()` (from `Clan.dll`).
- `DllServer.cpp:1864-1868`: the `bClan_UserTicket()` function skips the `hClanDLL` check when
  `USE_NEW_SQLFUNCTIONS` is active.

**RESOLVED**: with `USE_NEW_SQLFUNCTIONS` active, `Clan.dll` is NOT needed for clan ticket
functionality. The `CLANDB` class in `gameSQL.cpp` (`GetTicket` at `:463`, `ClanUserTicKets` at
`:521`, `ClanUserTicket` at `:495`) provides all required functionality. The `Clan.dll` source
absence is therefore a non-issue for this build.

---

## Server-side billing (Plane B summary)

This belongs primarily to [`../server/database-and-sql.md`](../server/database-and-sql.md), but the
web/billing crossover points are:

* **DB connection config** lives in the registry (`bin/Client/pristontale.reg`,
  `HKLM\SOFTWARE\PristonTale\GameServer`):
  `BillingDbIP=218.145.57.196`, `BillingDbID=sa`, `BillingDbPwd=vlrcutm!123`,
  `BillingDbName=BillingDB`, `LogDbIP=218.145.57.196`, `LogDbID=sa`, `LogDbPwd=vlrcutm!123`,
  `GameLogDB=GameLogDB`. And in `hotuk_server.ini` via `*ODBC_NAME 127.0.0.1`,
  `*ODBC_ACCOUNT sa`, `*ODBC_PASSWORD @pi31415`.
* **ODBC connect**: `src/server/gameSQL.cpp:109`
  `wsprintf(connectString,"DRIVER={SQL Server};SERVER=%s;DATABASE=%s;UID=%s;PWD=%s;", …)` →
  `SQLDriverConnect` (`:112`). Fallback credentials when `Odbc_Config.Dsn` is empty:
  `localhost\SQLEXPRESS`, `c8master/c8master` (`gameSQL.cpp:86-88`).
  `ODBC_CONFIG` struct (`src/server/Gamesql.h:132`): `Dsn[32]`, `Name[32]`, `Password[32]`,
  `Table[32]`, `Table_Id[32]`, `Table_Password` (int), `Table_Play` (int), `CloseAccount` (int).
  Global `extern ODBC_CONFIG Odbc_Config` (`Gamesql.h:146`).
* **Billing time display**: `*DISP_BILLING_TIME` / `*사용시간표시` parsed at
  `src/app/config/fileread.cpp:2155` → `rsServerConfig.DispBillingTime` (default 1). `*DISP_BILLING_GMT` is
  present but commented out in `hotuk_server.ini`.
* **Billing session log**: `Record_BillingLogFile()` (`src/server/OnSever.cpp:29403`) — signature:
  `int Record_BillingLogFile(rsPLAYINFO *lpPlayInfo, DWORD wParam, DWORD lParam, DWORD sParam, DWORD eParam)`.
  Appends to `LogFile\(Billing)<month>-<day>.log` a line of the form:
  `HH:MM:SS - ID( X ) Name( X ) IP( X ) - DisuseDay(N) dwPeriodTime(N) tTime(N) PcUse(N)`.
  Called at `OnSever.cpp:10946` and `:10971` with args
  `(lpPlayInfo, DisuseDay, dwPeriodTime, tServerTime, Bl_RNo)` — i.e.
  `wParam=DisuseDay`, `lParam=dwPeriodTime`, `sParam=serverTime`, `eParam=Bl_RNo (PCRNo)`.
  Called on user disconnect/session-end handling.
* **PC-room billing**: `sBILLING_INFO { int PCRNo; int EventPlay[2]; }` (`src/persistence/characters/record.h:339`),
  pointer `sBiInfo` declared `record.h:344`, allocated at `src/app/playmain.cpp:1671`.
  `PCRNo` = PC-room id; ties to the `PCRoom`/`PCRoomLog` SQL databases.
* **Portal**: `PTClassPortal.mdf` is the website/community-portal account DB. **No C++ source in
  this tree references `PTClassPortal` by name**; the portal is a separate web application not
  included in this drop. Mark portal-app code as **not present / UNVERIFIED**.

### `CLANDB` server-side clan SQL methods (from `gameSQL.cpp`)

| Method | Line | Behavior |
|---|---|---|
| `GetTicket()` | `463` | `rand() % 1000`, retries if 0 — returns value in range 1–999. |
| `ClanUserTicket(userid, chname, ip, ticket, gubun)` | `495` | If `gubun>0`: `DELETE FROM CT WHERE userid='...'`. If `gubun=0`: `INSERT INTO CT (userid,ChName,IP,ServerName,SNo)`. |
| `ClanUserTicKets(userid, chname, ip, ticket, gubun, CharType, CharLevel)` | `521` | Same as `ClanUserTicket` but also updates `UL SET ChType/ChLv` via `GetClanSubIDX`. |
| `ClanPointInsert(userid, chname, ip, ticket, Cpoint)` | (method in `Gamesql.h:122`) | Inserts siege points for a character — dispatched for `CLAN_INSERT_POINT` events. |
| `ClanUserMarkNum(userid, chname)` | (method in `Gamesql.h:123`) | Associates clan mark number with user. |

---

## Non-obvious conventions, gotchas, client-vs-server

* **`bin/WebServer` is NOT the game's account/billing server.** It is XAMPP, and the only live game
  use is `htdocs/clanfiles` (PHP → SQL Server `clandb`/`soddb`). Apache serves these on port 80;
  the clan-mark images are static BMPs in `ClanContent/` served by Apache.
* **MySQL (port 3306) is unused** by the game — all PHP uses `sqlsrv_*` against SQL Server.
  Editing `my.ini`/MySQL has no effect on clan features.
* **The HTTP client is the game CLIENT, not the server.** Clan operations are end-user-driven from
  the clan menu; the client itself reaches the clan/XAMPP host. The dedicated server only *tells the
  client where that host is* (`*CLAN_SERVER` → `smTRANSCODE_SERVER_INFO`).
* **`#ifdef __CLANSERVER__`** forces `nClanTicket=9999` (`auth.cpp:3632`) — i.e. a build flavor that
  trusts the ticket. Normal client builds carry the server-issued `ClanTicket`.
* **Two `connect_WEBdb` implementations** exist; the **WinINet `InternetOpenUrl` one (`:253`) is
  active**, the raw-Winsock one (`:380`) is `/* commented out */`. The Winsock version sends the URL
  as a literal `send()` payload (an old habit), not a proper HTTP/1.x request — do not resurrect it
  without rewriting as a proper HTTP client.
* **Response protocol** is line-oriented `Key=Value\r` (`$CR=chr(13)`); a few endpoints use `|`
  (`$CR2=chr(124)`). The C++ parses by `strstr` + `sscanf`, so **field order is irrelevant but
  field names must match exactly** (e.g. `Code=`, `CName=`, `CMoney=`, `CMem=`).
* **EUC-KR everywhere.** `isClanMember.php` sets `default_charset=EUC-KR`; clan names/notes are
  Korean. The C++ side defines `MBCSToUTF8`/`UTF8ToWeb`/`MBCSToWeb` helpers (`isaocheck.h:59-61`)
  for URL-encoding multibyte text, but no request path calls them: `makeClan` and the other
  requests put clan and character names into the URL as raw bytes. Client names are ASCII (see
  [name validation](../systems/localization.md#character-and-clan-name-validation)); keep
  encodings aligned or clan names corrupt.
* **Filename-case bug** (see above): C++ URL casing ≠ on-disk PHP filenames; only safe on
  case-insensitive web servers (Windows/IIS). Deploying on Linux Apache breaks certain endpoints.
* **Apache `DocumentRoot`**: `bin/WebServer/apache/conf/httpd.conf` points
  `DocumentRoot` to `…\bin\WebServer\htdocs`, so `htdocs/clanfiles/` is served at
  `/clanfiles/` with zero extra configuration. No `.bat` or deploy script copies web files.
* **Hard-coded credentials/IPs** are committed: PHP DB `c8master/c8master` (`settings.php`);
  server billing DB `sa/vlrcutm!123` (`pristontale.reg`); ODBC `sa/@pi31415`
  (`hotuk_server.ini`); fallback clan hosts `211.39.144.157/158` (`auth.cpp:3647-3648`). Anyone
  re-hosting must change all of these.
* **`write_ClanImageFile` is functionally dead**: the main POST block for
  `clan_insertClanImage.php` is `/* commented out */` at `isaocheck.cpp:3956-3971`. Only the
  subsequent `for` loop at `:3979` (also targeting `clan_insertClanImage.php`) is active, but
  since the PHP endpoint doesn't exist in `htdocs/`, the upload will silently fail.

---

## Cross-links

* [`../server/database-and-sql.md`](../server/database-and-sql.md) — the SQL Server / ODBC layer
  (`gameSQL.cpp`, `PristonSQLDll`), and the `accountdb`/`BillingDb`/`PTClassPortal`/`PCRoom`/`SodDb`
  schemas. **This is where the actual billing/portal DB tables should be documented.** Does not yet
  exist on disk (2026-06).
* The clan **UI/menu** client code (`src/TJBOY/clanmenu/*`, `cE_*`) that enqueues
  `AUTH_QUE_CMD_*` — candidate for a sibling "clan system / UI" doc.
* `src/network/dispatch/netplay.cpp` / `src/network/protocol/smPacket.h` (`smTRANSCODE_SERVER_INFO`, `TRANS_SERVER_LIST`) — see the
  networking/packet doc for how the clan-server address reaches the client.
* `src/server/DllServer.cpp` — dispatches `CLAN_USER_TICKET`/`CLAN_INSERT_POINT` events to
  `sqlClanDb` or `BillSql` (Clan.dll) based on `USE_NEW_SQLFUNCTIONS`.

---

## Open items / UNVERIFIED

* `bin/Server/Clan.dll` source not located in `src/`. **PARTIALLY RESOLVED**: `USE_NEW_SQLFUNCTIONS`
  is defined in `src/app/config/NetType.h:23`, so the `CLANDB` methods in `gameSQL.cpp` are used instead of
  `Clan.dll` for ticket operations. `Clan.dll` is still loaded (`DllServer.cpp:350`) but falls
  through to the new SQL path. The only `Clan.dll`-exclusive function that may remain active is
  `ClanUserMarkNum` (clan mark association) — not wrapped by `#ifdef USE_NEW_SQLFUNCTIONS` in
  the visible source; verify `DllServer.cpp` around `CLAN_USER_MARK_NUM` event handling.
* `PTClassPortal` portal **web application** code is not in this tree; only `PTClassPortal.mdf`
  exists. Confirmed: no `.cpp`/`.h` in `src/` references `PTClassPortal` by name.
* `tjboyh/*.php` endpoints (`clan_readClanName.php` `:1945`, `updateFlag.php` `:3351`,
  `clan_WarehouseRight.php` `:3271`, `clan_insertClanImage.php` `:3957/:3982`, `ktj_login.php`
  `:4064`) referenced by C++ but **absent** from `htdocs/`. These go to bare `http://%s/...`
  (no `:port`, different `tjboyh/` base path). Assumed legacy/unused.
* **STILL OPEN**: `docs/server/database-and-sql.md` does not yet exist; the `accountdb`,
  `BillingDb`, `PTClassPortal`, `PCRoom`, `SodDb` table schemas remain undocumented.
* `ClanUserMarkNum` path: `CLANDB::ClanUserMarkNum` at `gameSQL.cpp:567` is a stub that
  `return 0`s. The `CLAN_GET_MARKCODE` event handler in `DllServer.cpp:2317-2334` calls only
  `BillSql.ClanUserMarkNum()` (from `Clan.dll`) with **no `USE_NEW_SQLFUNCTIONS` alternative**.
  This means **clan-mark number assignment on the server requires `Clan.dll`**; without it, the
  call is skipped (`BillSql.ClanUserMarkNum` will be NULL since `Clan.dll` fails to load). The
  practical effect: if `Clan.dll` is absent, clans can still be created and members can
  join/leave, but the server will not call back to assign clan mark numbers to players
  (`lpPlayInfo->CallBack_ClanMarkNum(Result)` is never called). PARTIALLY UNVERIFIED —
  the downstream effect on gameplay requires testing.
