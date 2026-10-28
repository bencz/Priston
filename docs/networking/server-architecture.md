# Server Architecture

## Purpose

This document describes the dedicated server architecture of Priston Tale Classic.  The same source tree under `src/` compiles both the game client (`game.exe`) and the game server (`ServerRelease.exe`/`DebugServer.exe`), selected by the `_W_SERVER` preprocessor define (see `src/network/transport/smwsock.h:68`).  The server side is concentrated in `src/Server/` and the main packet dispatch loop in `src/server/OnSever.cpp` (note the deliberate typo in the file name; that is the real file name).

The dedicated server is a Windows 32-bit process that accepts raw TCP connections from game clients, maintains authoritative game state for up to 1 024 simultaneous players per GameServer instance, persists character data to flat binary files on disk and to a SQL database via ODBC, and communicates with several helper processes (DataServer, AreaServer, login/billing, Clan) through the same TCP socket layer.

---

## Key Files

| Path | Role |
|------|------|
| `src/server/OnSever.cpp` | Heart of the server (~36 450 lines).  Packet dispatch (`RecvPlayData`), connection/disconnection handlers, all game-logic handlers for server-side packet codes, main server loop `srPlayMain()`, NPC AI loop `srAutoPlayMain()`, billing loop `srBillingMain()`, admin commands, anti-cheat recording.  Entry point is `ServerWinMain()` at line 26761. |
| `src/server/onserver.h` | Declarations shared between server modules: `STG_AREA`, `STG_CHAR_INFO`, `STG_ITEMS`, `rsBLESS_CASTLE`, `rsCURRENCY_LOG`, helper function prototypes, extern globals (`StageArea`, `rsPlayInfo`, `rsServerConfig`, etc.). |
| `src/network/protocol/smPacket.h` | Shared client+server packet structures and opcodes.  Defines `rsPLAYINFO` (the per-connection player state class, ~600 fields), `rsSERVER_CONFIG`, `smCHAR_INFO`, `TRANS_*` packet structs, all `smTRANSCODE_*` opcode constants. |
| `src/network/transport/smwsock.h` | TCP socket wrapper `smWINSOCK`; defines `CONNECTMAX` (1 024 on the GameServer, 4 096 on the DataServer, 64 on the client). |
| `src/server/DllServer.h` / `DllServer.cpp` | Billing DLL interface: `bSql_LogOn`, `bSql_Logout`, `bSql_PCUse`, asynchronous SQL logging queues for login/session events, items, and events.  All SQL calls are dispatched via `SQL.DLL` loaded by `LoadLibrary("SQL")`.  `DllServer.cpp:94`: `LOG_SQL_BUFF_MAX=2048`. |
| `src/server/Gamesql.h` / `gameSQL.cpp` | Direct ODBC classes `ACCOUNTDB` and `CLANDB` (only compiled under `_W_SERVER`, `USE_NEW_SQLFUNCTIONS`): login/logout SQL procedures, item log, SOD records, clan points, IP recording.  Enabled at startup via `#ifdef USE_NEW_SQLFUNCTIONS` path in `InitAll()`. |
| `src/server/openlive.h` / `openlive.cpp` | OpenLive billing server packet handler (`RecvOpenLivePacket`): validates session tickets sent by the billing system and updates `rsPLAYINFO` billing fields. |
| `src/server/PartySever.cpp` | Party management methods implemented on `rsPLAYINFO`: `CreateParty`, `JoinPartyPlayer`, `DeletePartyPlayer`, `ChangePartyPlayer`, `UpdatePartyPlayer`, `UpdatePartyPlayInfo`, `GetPartyMoney`, `GetPartyExp`, etc. |
| `src/server/PartyMsg.h` | Language-switched include for party-related chat strings. |
| `src/network/transport/AreaServer.h` / `AreaServer.cpp` | Client-side Area Server control thread: tracks which GameServer IP should serve the client's two loaded stage fields and reconnects when the IP changes (used by the client, not the server binary). |
| `src/server/svrEventGame.h` | Inline implementation of the seasonal/event chat-trigger system (`sveFiltChatMsg`, `rsEventGame_State_Init`). Compiled into `OnSever.cpp` via `#include`. |
| `src/server/svrEventSpawn.h` / `svrEventSpawn.cpp` | Hardcore/wave event spawn system: `rsEVENT_SPAWN` class; `InitCoreMonster`, `OpenCoreMonster`, `OpenCoreMonsters`, `KillMonstersAll`, etc. |
| `src/server/Set_EventSpawn.h` | Language-dispatched include of the per-language event-spawn configuration (e.g. `Language/Japanese/J_Set_EventSpawn.h`, `Language/English/E_Set_EventSpawn.h`). |
| `src/Language/English/E_Set_EventSpawn.h` | English-locale event spawn config: field 42, `EVENTSPAWN_PLAYING_TIME=15` (minutes), `EVENTSPAWN_OPEN_TIME=60` (minutes), wave monsters with 45/30/20/5% weight, boss rounds. |
| `src/Language/Japanese/J_Set_EventSpawn.h` | Japanese-locale event spawn config: identical structure to the English version. |
| `src/server/serverlog.h` | Korean-language printf-style log message macros (`msg1000` through `msg11000`, `msgHack`, `msgHighItem`, etc.).  These are `#define` format strings for `fprintf` to log files. |
| `src/server/E_serverlog.h` | English-language equivalents of all `serverlog.h` macros (same macro names, English text). Active when `_LANGUAGE_ENGLISH` is defined. |
| `src/server/HackTrap.h` | `rsHackTrap_FieldNPC[]` array: maps field index (0–50) to allowed NPC service bitmask (`sinNPC_SHOP`, `sinNPC_MIX`, etc.); used to detect players accessing NPC menus from the wrong field. |
| `src/server/ClientFuncPos.h` / `ClientFuncPos.cpp` | Client executable function-address verification: `rsAddClientFuncPos`, `rsRecvClientFuncPos`, `rsGetClientPos`, `rsSendFuncMemToClient`, `rsCompClientFuncMem`, `rsCheckClientFuncMem`. |
| `src/server/svr_Damage.h` / `Svr_Damge.cpp` | Server-side damage validation and packet crypto: `rsRecvAttackData` (line 4274), `rsSetDamagePacketKey` (line 5582), `rsDecodeDamagePacket` (line 5767), `rsEncodeDamagePacket` (line 5794), `rsRecordDamageError` (line 5849), checksum helpers `dm_GetDamgeChkSum`/`dm_GetRangeDamgeChkSum`. |
| `src/server/ServerMsg.h` | Language-dispatched include of server chat strings (broadcast messages, hack warnings, billing expiry notices). |
| `src/server/BlessCastle.h` | Hard-coded spawn coordinates for Bless Castle soldiers, crystal towers, and the Valhalla Tower NPC. |
| `src/server/AutoDropItem.h` | Tables `rsPresentItem_LevelType_1/2[class][tier][2]` for level-up gift items per character class. |
| `src/server/svrHaQuest.h` | Inline switch table for Ha (tutorial) quest item rewards, compiled into `OnSever.cpp`. |
| `src/server/SqlStructuresh.h` | Plain C structs for SQL data transfer: `JUNGIP`, `LogITEM`, `LogITEM_TRADE`, `LogGiftITEM`. |
| `src/server/PristonSQLDll.h` | Declaration of the legacy `PristonSQLDll.dll` export interface (`SQLLoginProcess`, `SQLLogoutProcess`, etc.). |
| `src/app/config/NetType.h` | Top-level feature flag file (`_NEW_ITEM_FORMCODE_`, `_WINMODE_DEBUG`, `USE_NEW_SQLFUNCTIONS`, `USE_NEW_FEATURES`). Does NOT define `_W_SERVER`; that must come from the project preprocessor settings. |
| `src/network/dispatch/netplay.cpp` | Shared client+server packet receive pump (~12 850 lines).  On the server path all incoming data is routed through `RecvPlayData` which dispatches by opcode. `ConnectPlayer` (line 5723) / `DisconnectPlayer` (line 5761) call `Serv_ConnectPlayer` / `Serv_DisconnectPlayer` when `ServerMode==TRUE`. |

---

## Preprocessor Distinctions: Client vs. Server

| Symbol | Meaning |
|--------|---------|
| `_W_SERVER` | Defined for the server build.  Enables the `CONNECTMAX=1024` branch in `smwsock.h:75`, compiles the full SQL ODBC layer in `Gamesql.h:7`, compiles billing DLL glue in `DllServer.cpp`, and enables server-only packet handlers throughout `OnSever.cpp`. |
| `_W_DATA_SERVER` | Specialization of `_W_SERVER` for the DataServer process (`CONNECTMAX=4096`, `smwsock.h:71`).  Must be defined alongside `_W_SERVER`. |
| `ServerMode` | Runtime integer flag (`OnSever.cpp:520`); set to `TRUE` by `InitAll()` at startup.  Used in `netplay.cpp:5728` to branch `ConnectPlayer` → `Serv_ConnectPlayer`. |
| `AreaServerMode` | Runtime flag; set when the process acts as an AreaServer relay.  Many `netplay.cpp` paths branch on this flag. |
| `AutoPlayServer` | Set from `rsServerConfig.AutoPlayer` in `InitAll()` (`OnSever.cpp:11136`).  `1` when the server process manages NPC/monster AI. |
| `UserPlayServer` | Set to `TRUE` dynamically when the first `smTRANSCODE_TRANSPLAYDATA` packet arrives from a real player (`OnSever.cpp:21708`).  Activates the `srAutoTransPlay()` UserPlay path. |
| `LoginServer` | Set to `TRUE` when the login/billing thread is first launched (`OnSever.cpp:27669`).  Controls whether `srBillingMain()` runs each tick. |
| `_LANGUAGE_*` | Selects the language-variant header for all string tables and spawn configs. |

---

## Server Processes and Their Roles

The game separates functionality across several processes.  The source tree compiles them all, selected by compile-time flags and runtime config.

| Process name (binary) | Role |
|-----------------------|------|
| **GameServer** (`ServerRelease.exe`) | Authoritative game simulation: player movement/combat validation, item management, NPC AI (`AutoPlayServer=1`, `UserPlayServer=1`).  Up to `CONNECTMAX=1024` concurrent connections per instance. |
| **DataServer** | Central data relay / world-state broker.  Receives `smTRANSCODE_SEND_DATASERVER` packets forwarded by clients and re-broadcasts to all connected GameServers.  `CONNECTMAX=4096` (`_W_DATA_SERVER`). |
| **AreaServer** | Maps which GameServer IP owns each field.  Broadcasts `smTRANSCODE_AREA_SERVER_MAP` (`0x50324000`) to clients via the `TRANS_SEVER_MAP` structure (up to `SERVER_MAP_MAX=64` field-to-IP entries, `smPacket.h:2407`). |
| **Login / Billing Server** (`LoginServer=1`) | Authenticates accounts, tracks session time, calls `bSql_LogOn` / `bSql_Logout` through the billing DLL.  The OpenLive server communicates via `PACKET` / `RPACKET` structures (`openlive.h`). |
| **Clan Server** | Manages clan data; IP configured in `rsSERVER_CONFIG.szClanServerIP[CLAN_SERVER_MAX]` (up to 3 entries).  Clan ticket and point operations call `bClan_*` functions in `DllServer.h`. |
| **PostBox / Gift-Express Server** | Delivers mail items stored in `rsPOST_BOX_ITEM` structs.  Managed through `rsLoadPostBox` and the `POST_ITEM_MAX=500` item ring. |
| **FuncBox / ControllerUser / BlackUser** | Secondary helper processes. `bin/Server/ControllerUser.exe` is a precompiled PE32 executable (651 264 bytes, Win32 GUI i386, dated 2003-05-03). `bin/Server/FuncBox/` is a directory containing only `15122.dat` — no executable is present. `bin/Server/BlackUser/` is an empty directory. No C++ source for any of these is in the `src/` tree. |
| **DebugServer** (`DebugServerMode=1`) | Debug build of the GameServer with extended logging.  Activated either by the "penguin-pc" hostname check (`OnSever.cpp:11063`) or when `rsServerConfig.TestSeverMode == (rsServerConfig.LimitVersion+1)*88` (`OnSever.cpp:1459`). |

### Process Startup Sequence

1. `ServerWinMain()` (`OnSever.cpp:26761`) sets up the Win32 window and calls `SetupDefWindow()`.
2. `SetupDefWindow()` calls `rsRefreshConfig()` which loads `hotuk_server.ini` via `smConfigDecode()` and populates `rsServerConfig` (`OnSever.cpp:1421`).
3. `WM_CREATE` fires `InitAll()` (`OnSever.cpp:11035`) which:
   - Detects "penguin-pc" hostname → sets `DebugServerMode`.
   - Calls `Server_AllocMemory()` to heap-allocate `rsPlayInfo[CONNECTMAX]`, `chrAutoPlayer[AUTOPLAYER_MAX]`, etc.
   - Loads monsters, items, NPCs, stages.
   - Sets `AutoPlayServer = rsServerConfig.AutoPlayer` (`OnSever.cpp:11136`).
   - Calls `SetTimer(hwnd, 0, 100, NULL)` to start the 100ms game tick (`OnSever.cpp:11148`).
4. `WM_TIMER` fires every 100ms → calls `srPlayMain()`.
5. `UserPlayServer` becomes `TRUE` when the first real player `smTRANSCODE_TRANSPLAYDATA` arrives.
6. `LoginServer` becomes `TRUE` when the login thread is first spawned by the billing path.

**Note**: There are no command-line argv flags to select DataServer vs. GameServer vs. LoginServer mode.  The compile-time `_W_DATA_SERVER` define controls CONNECTMAX and other DataServer-specific behavior. Runtime `AutoPlayServer`, `UserPlayServer`, and `LoginServer` flags are set by activity and config, not by startup arguments.

### Inter-process Packet Routing

Four `rsSend*` functions wrap outgoing cross-process packets by prepending a routing opcode.  All use `TRANS_SEND_DATASERVER` as the envelope struct:

```
src/server/OnSever.cpp:16182  rsSendDataServer()    → smTRANSCODE_SEND_DATASERVER  (0x50320100)
src/server/OnSever.cpp:16202  rsSendGameServer()    → smTRANSCODE_SEND_GAMESERVER  (0x50320110)
src/server/OnSever.cpp:16222  rsSendAreaServer()    → smTRANSCODE_SEND_AREASERVER  (0x50320120)
src/server/OnSever.cpp:16243  rsSendAGameServer()   → smTRANSCODE_SEND_AGAME_SERVER (0x50320130)
```

Each function wraps the inner `smTRANS_COMMAND` payload in a `TRANS_SEND_DATASERVER` envelope and sends it via `lpsmSock->Send2()`.  The receiver strips the outer header before processing the inner payload.  Additional PrimeItem variants exist: `rsSendAGameServer_PrimeItem2()` (line 16264), routing with `smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA2` (`0x50320140`).

---

## The `rsPLAYINFO` Class (Per-Connection Player State)

Defined in `src/network/protocol/smPacket.h:1094–1679` (class body confirmed by reading source).  One instance exists per socket slot in the heap-allocated array `rsPlayInfo[CONNECTMAX]` (allocated in `Server_AllocMemory()` at `OnSever.cpp:1371`, declared at `OnSever.cpp:804`).  `smWSock[cnt].ExtData1` points to the corresponding `rsPLAYINFO` entry (`OnSever.cpp:11300`).

The following table lists the important members with source-confirmed field names, types, and meanings (comments translated from Korean source). Field locations are `src/network/protocol/smPacket.h:1094–1679` unless noted.

| Field | Type | Meaning |
|-------|------|---------|
| `szID[32]` | `char[]` | Account login ID |
| `szName[32]` | `char[]` | Character name |
| `dwCode_ID` | `DWORD` | Speed-sum hash of the account ID, used for fast lookup |
| `dwObjectSerial` | `DWORD` | Unique object serial for this character instance |
| `lpsmSock` | `smWINSOCK*` | The connected socket |
| `smCharInfo` | `smCHAR_INFO` | Full character stats (level, job, attributes, HP/MP, etc.) |
| `Position` | `rsPLAYPOS` | Current field area, X/Y/Z position |
| `lpAreaPlayInfo` | `rsPLAYINFO**` | Pointer into the per-area player list |
| `ServerMoney` | `int` | Server-authoritative gold amount |
| `WareHouseMoney` | `int` | Gold stored in warehouse |
| `InvenItemInfo[]` | `sTHROW_ITEM_INFO[INVEN_ITEM_INFO_MAX+16]` | Server-side inventory shadow (anti-cheat) |
| `WareHouseItemInfo[120]` | `sTHROW_ITEM_INFO[]` | Server-side warehouse shadow |
| `ThrowItemInfo[]` | `sTHROW_ITEM_INFO[THROW_ITEM_INFO_MAX]` | Items on the ground thrown by this player |
| `dwPartyInfo` | `DWORD` | Party role: `PARTY_STATE_NONE=0`, `PARTY_STATE_MASTER=1`, `PARTY_STATE_MEMBER=2` |
| `lpPartyMaster` | `rsPLAYINFO*` | Pointer to the party master's `rsPLAYINFO` |
| `lpPartyPlayers[PARTY_PLAYER_MAX]` | `rsPLAYINFO*[6]` | Party member list (master holds all 6 slots) |
| `AdminMode` | `int` | Admin privilege level (0 = none) |
| `HideMode` | `int` | Admin invisibility flag |
| `AdminIP` | `int` | Connected via admin IP range |
| `dwConnectTime` | `DWORD` | Tick when the connection was established |
| `dwLastRecvTime` | `DWORD` | Tick of most recent packet received (used for timeout detection) |
| `CrackWarning` | `int` | Accumulated anti-cheat violation score |
| `WarningCount` | `int` | General warning accumulation counter |
| `BadPlayer` | `int` | Soft-ban flag (no hard disconnect, but actions denied) |
| `UserPacketLoop` / `BefUserPacketLoop` | `int` | Packets received this second / previous second (anti-flood) |
| `AttackCount` / `dwAttackTime` | `int` / `DWORD` | Attack-rate tracking for speed-hack detection |
| `DamagePacketCount` / `dwDamagePacketTime` | `int` / `DWORD` | Damage packet flood detection |
| `Macro_PosX/Z/AngY` / `dwMacroTime` | `int/DWORD` | Macro (auto-mouse) detection: records repeated identical positions |
| `dwClientFuncChk_1/2` | `DWORD` | Client function-address checksums for tamper detection |
| `ClientFuncPos` fields | `DWORD` | Timing/count state for anti-cheat code-segment verification |
| `dwDamagePacketKey[2]` | `DWORD[2]` | Damage packet XOR encryption key (receive side) |
| `dwDamagePacketKey2[2]` | `DWORD[2]` | Damage packet XOR encryption key (send side) |
| `szGuid[128]` | `char[]` | Session GUID from the billing system |
| `DisuseDay` | `time_t` | Account expiry date |
| `UsePeriod` | `int` | Remaining play time (seconds) for time-based billing |
| `GpCode` / `GpType` / `Bl_RNo` | `int` | Billing service codes |
| `szGPCode[32]` | `char[]` | Billing GP code string |
| `dwPeriodTime` | `DWORD` | Server tick when the billing period expires |
| `dwSendFrames[CONNECTMAX]` | `DWORD[]` | Per-peer send frame stamps (prevents re-sending stale state) (`smPacket.h:1242`) |
| `srPlayBuff[srPLAYBUFF_MAX+1][TRANS_BUFF_SIZE]` | `char[][]` | Ring buffer for outgoing position/action data |
| `lpRecordDataBuff` | `char*` | Heap buffer for the character's binary save record |
| `lpPostBoxItem` | `rsPOST_BOX_ITEM*` | Heap-allocated mail box (up to `POST_ITEM_MAX=500` items) |
| `lpRecordBase` | `rsRECORD_DBASE*` | Database record object |
| `dwClanCode` | `DWORD` | The clan this character belongs to |
| `sBlessCastle_Damage[2]` | `short[2]` | Siege damage dealt / kill count for Bless Castle scoring |
| Skill time fields (`dwSkill_*_Time`, `dwSkill_*_Param`) | `DWORD` | Expiry ticks for all server-tracked buffs (Automation, Maximize, HolyBody, Vanish, etc.) |
| `dwForceOrb_*` | `DWORD` | Force Orb buff state |
| `dwPrimeItem_*` | `DWORD` | Premium item buff expiry (ThirdEyes, ExpUp, VampCuspid, ManaRecharging, etc.) |
| `ServerPotion[3][4]` | `int[][]` | Server-side potion count validation array |
| `bSkillPoint[SKILL_POINT_COLUM_MAX]` | `BYTE[16]` | Server mirror of the character's skill point allocation |
| `spExp_Start`, `spMoney_Start`, `spLevel_Start` | `INT64`/`int` | Snapshot at login for session XP/money audit |
| `spEXP_Out` | `std::int64_t` | Running total of EXP this game server has sent to the player in `TRANS_ADD_EXP` awards (solo and party); XORed into each award's `ExpOutCode`, checked by `rsCheckTotalExpMoney()` and reported to the data server by `rsSendGameServerExp()` |
| `dwGameServerExp[8]` | `std::int64_t[8]` | Data-server side: highest EXP total reported by each game server (`ServerCode` index) through `smTRANSCODE_CHECK_EXPDATA`; summed by the record-save EXP validation |
| `Event_*` fields | `int`/`DWORD` | Per-session event state (SOD score, event count, event mode) |
| `dwConnectCount` | `DWORD` | Monotonically increasing connection counter used to invalidate stale queue entries |
| `UnsaveMoney` | `int` | -1 until character saves gold; used to detect unsaved state |
| `AdminOperMode` | `int` | Admin operation index (separate from `AdminMode`; used for per-admin-IP routing) (`smPacket.h:1104`) |
| `dwDataError` | `DWORD` | Data-error bitmask; `rsDATA_ERROR_WAREHOUSE (1)` flags warehouse integrity failure (`smPacket.h:1106`) |
| `TransInfoFlag` | `int` | Ready flag for data transmission: `0`=not ready, `1`=ready to send (`smPacket.h:1108`) |
| `SystemLine` | `int` | System-line index; used to route data between distinct server processes (`smPacket.h:1111`) |
| `CharLoadingCount` | `int` | Number of character-load retries; if exceeded, server disconnects the client (`smPacket.h:1113`) |
| `SendListCnt` | `int` | Count of entries in the outbound send list for this session (`smPacket.h:1118`) |
| `dwDecPacketCode` | `DWORD` | Per-session XOR key for `ENCODE_PACKET2` decryption (`smPacket.h:1120`) |
| `bPacketXor[2]` | `BYTE[2]` | Additional XOR byte pair for packet decryption (`smPacket.h:1121`) |
| `dwDecPacketTime` / `dwDecPacketTime2` | `DWORD` | Tick when packet encryption key was set / when it expires (`smPacket.h:1122–1123`) |
| `CharLevelMax` | `int` | Maximum level cap enforced for this session (taken from the server's character level table) (`smPacket.h:1127`) |
| `dwNoticeCount` | `DWORD` | Count of notice messages sent to this player (`smPacket.h:1128`) |
| `srPlayBuff[5][4096]` | `char[][]` | 5-slot ring buffer for outgoing play-data (size `TRANS_BUFF_SIZE=4096`, slots = `srPLAYBUFF_MAX+1=5`) (`smPacket.h:1130`) |
| `OpenWarehouseInfoFlag` | `int` | Whether the warehouse item-info shadow has been populated (`smPacket.h:1139`) |
| `dwTradePotionInfo[16]` / `TradePotionInfoCount` | `DWORD[16]`/`int` | Temporary potion state during a trade session (`smPacket.h:1142–1143`) |
| `sMyShopList[32]` / `MyShopListCount` | `sMYSHOP_SELL_INFO[32]`/`int` | Personal-shop listing: up to 32 items with code, head, checksum, price (`smPacket.h:1145–1146`) |
| `dwRecvTimePlayBuff` | `DWORD` | Tick when last play-buff data was received from this client (`smPacket.h:1156`) |
| `srSendPlayBuffCnt` / `srRecvPlayBuffCnt` | `DWORD` | Rolling send/receive play-buff counters (`smPacket.h:1157–1158`) |
| `ChatMsgMode` / `szChatMessage[256]` | `int`/`char[]` | Chat moderation mode and the last chat message text (`smPacket.h:1162–1163`) |
| `UpdateInfo_WaitCounter` / `UpdateInfo_WarnigCounter` | `int` | Update-packet rate limiting: wait counter and warning counter for flood-control (`smPacket.h:1174–1175`) |
| `PostPassFailCount` | `int` | Failed post-box password attempts (locks post access after threshold) (`smPacket.h:1179`) |
| `LastTransPlayUserCount` / `LastTransAutoPlayCount` | `int` | Count of other player / NPC packets forwarded in last tick (flood check) (`smPacket.h:1187–1188`) |
| `SendPlayGroupCount` | `DWORD` | Rolling count of `PLAYDATAGROUP` batches sent; encoded into `dwSendCode` high bit (`smPacket.h:1193`) |
| `MonTranCount` / `CharTransCount` | `DWORD` | Monster / character translation (move) counter; used for anti-warp detection (`smPacket.h:1195–1196`) |
| `HitMonsterCount` | `int` | Hits on monsters in the current tick; contributes to speed-hack heuristics (`smPacket.h:1198`) |
| `lpChrTarget` / `dwTarObjSerial` | `smCHAR*`/`DWORD` | Most-recent attack target and its serial (used for priority-targeting and AI) (`smPacket.h:1199–1200`) |
| `MonsterKillCounter` | `int` | Running monster kill count for this session (`smPacket.h:1211`) |
| `dwLastTradeChksum` / `dwLastTradeTime` | `DWORD` | Checksum and tick of the most recent successful trade (replay-attack prevention) (`smPacket.h:1212–1213`) |
| `Send_AttackCount` / `Send_AttackDamage` | `int` | Self-reported attack stats from client (not trusted; used in server-side comparison) (`smPacket.h:1226–1227`) |
| `Recv_AttackCount` / `Recv_AttackDamage` | `int` | Server-counted attack stats for cross-validation with client reports (`smPacket.h:1228–1229`) |
| `dwMacroTime` / `Macro_PosX/Z/AngY` | `DWORD`/`int` | Macro (auto-click) detection: last checked tick and repeated position/angle values (`smPacket.h:1233–1238`) |
| `RecordWarningCount` / `RecordWarningExp` | `int` | Record (save) anomaly warning counter and the exp delta at the last warning (`smPacket.h:1309–1310`) |
| `dwClentOS` / `wClentOSVersion[2]` | `DWORD`/`WORD[2]` | Client-reported OS type and version major/minor (from `smTRANSCODE_CLIENTINFO` packet) (`smPacket.h:1312–1313`) |
| `dwClentModulChkSum` / `ClentModuleCount` | `DWORD`/`int` | Client module (process list) checksum and count (`smPacket.h:1314–1315`) |
| `dwHaQuestItemCount` | `DWORD` | Ha-quest (tutorial) item counter (`smPacket.h:1608`) |
| `szUserExpTimeID[32]` / `szUserExpTimeName[32]` / `dwExpGameTime` | `char[]`/`DWORD` | Vietnam-specific time-limited EXP session: ID, name, play-time tick, check value (`smPacket.h:1612–1616`) |

### Key Methods on `rsPLAYINFO`

Defined in `src/server/PartySever.cpp` (and declared in `src/network/protocol/smPacket.h`):

| Method | Signature | Behavior |
|--------|-----------|----------|
| `CreateParty` | `int(rsPLAYINFO*)` | Creates a new party; `this` becomes master; invites `lpPlayInfo` as first member.  `src/server/PartySever.cpp:111` |
| `JoinPartyPlayer` | `int(rsPLAYINFO*)` | Adds a member to the master's party (up to `PARTY_PLAYER_MAX=6`).  `PartySever.cpp:141` |
| `DeletePartyPlayer` | `int(rsPLAYINFO*)` | Removes a member; sends `smTRANSCODE_PARTY_RELEASE` to that member.  `PartySever.cpp:167` |
| `ChangePartyPlayer` | `int(rsPLAYINFO*, rsPLAYINFO*)` | Replaces an existing member (used on character reconnect with different socket).  `PartySever.cpp:198` |
| `UpdatePartyPlayer` | `int()` | Broadcasts `TRANS_PARTY_USERS` (opcode `smTRANSCODE_PARTY_UPDATE=0x484700A0`) to all party members.  `PartySever.cpp:237` |
| `UpdatePartyPlayInfo` | `int()` | Broadcasts `TRANS_PARTY_PLAYINFO` (opcode `smTRANSCODE_PARTY_PLAYUPDATE=0x484700A3`) with HP/position updates.  `PartySever.cpp:316` |
| `SendPartyData` | `int(rsPLAYINFO*, char*)` | Forwards a raw packet to all party members except the sender.  `PartySever.cpp:57` |
| `SendPartyMessage` | `int(char*, DWORD)` | Sends a whisper-style chat message to all party members.  `PartySever.cpp:78` |
| `GetPartyExp` | `int(smCHAR*, rsPLAYINFO*)` | Distributes experience among party members weighted by level average, sending one 64-bit `TRANS_ADD_EXP` per recipient.  `src/Server/PartySever.cpp:475` |
| `GetPartyMoney` | `int(sITEMINFO*, rsPLAYINFO*)` | Distributes dropped gold.  `PartySever.cpp:565` |
| `AddServerMoney` / `SubServerMoney` / `SetServerMoney` | `int(int, int)` | Modify `ServerMoney` with optional `WHERE_*` audit code parameter.  `smPacket.h:1672` |

---

## The `rsSERVER_CONFIG` Struct

Defined in `src/network/protocol/smPacket.h:2434`.  Populated from `hotuk_server.ini` by `rsRefreshConfig()` (`OnSever.cpp:1413`) via `smConfigDecode("hotuk_server.ini")` (`OnSever.cpp:1421`).

Selected fields:

| Field | Type | Meaning |
|-------|------|---------|
| `ServerCode` | `DWORD` | Numeric server identifier; stored in `smTransCommand.LParam` on cross-server packets |
| `szServerName[32]` | `char[]` | Server name string; used for ODBC connection in `ACCOUNTDB::Initialize()` |
| `ConnectUserMax` | `DWORD` | Maximum concurrent connections; sets `rsConnectUserLimit` (`OnSever.cpp:1443`) |
| `TestSeverMode` | `int` | Test-server flag; also sets `DebugServerMode` when `TestSeverMode==(LimitVersion+1)*88` |
| `AutoPlayer` | `DWORD` | Enables monster/NPC AI (`AutoPlayServer`); set during `InitAll()` |
| `DisableParty` | `DWORD` | Disables party system globally |
| `EnablePlayerKill` | `DWORD` | Enables PK system |
| `BlessCastleMode` | `int` | Enables the Bless Castle siege feature |
| `sBlessCastle_StartTime[2]` | `short[2]` | Siege start time `[hour, minute]` |
| `Event_*` fields (30+) | `int` | Per-event toggles (Crystal, HardCore, Mandoo, ExpUp, CoupleRing, etc.) |
| `EventPlay_BitMask` | `int` | Bitmask combining multiple active event flags |
| `ClientCheckSumCount` / `dwClientCheckSum[32]` | `int` / `DWORD[32]` | Whitelist of allowed client executable checksums |
| `dwSafeClientCode[32]` | `DWORD[32]` | Additional safe client function-code hashes |
| `LimitVersion` / `LimitVersionMax` | `int` | Minimum/maximum allowed client version numbers |
| `szAdminPassword[3][32]` | `char[][]` | Three admin passwords for different privilege levels |
| `szAdminIP[16]` | `char[]` | Single admin IP string (legacy field) |
| `AdminIP[ADMIN_IP_MAX][2]` | `DWORD[][2]` | Admin IP range table (start/end), up to 16 entries |
| `DisableIP[DISABLE_IP_MAX][2]` | `DWORD[][2]` | Blocked IP ranges (up to 500) |
| `EnableIP[ENABLE_IP_MAX][2]` | `DWORD[][2]` | Whitelisted IP ranges (up to 100) |
| `SystemIP[SYSTEM_IP_MAX][2]` | `DWORD[][2]` | System process IPs exempt from connection limits (up to 32) |
| `LoginServerIP[LOGIN_IP_MAX][2]` | `DWORD[][2]` | Billing/login server IP ranges (up to 16) |
| `szClanServerIP[CLAN_SERVER_MAX][20]` / `ClanServerPort[3]` | strings/int | Clan server connection addresses (up to 3) |
| `AreaServer` | `TRANS_SEVER_MAP` | Embedded area-server field→IP map (up to 64 entries) (`smPacket.h:2592`) |
| `ForeverBlockMode` | `int` | Makes block (ban) permanent rather than temporary |
| `ClientFuncCheckMode` | `int` | Enables client function-address checking |
| `CheckPlayField` | `int` | Validates client position matches a known field |
| `CrazyPacketMode` | `int` | Extra flood-control mode |
| `GameGuard_Auth` | `int` | Enables nProtect GameGuard mutual authentication |
| `TT_DataServer_*` / `TT_DATA_SERVER_INFO[16]` | `int` / struct | TournamentTracker (TT) DataServer connection list |
| `szBackupPath[80]` | `char[]` | Path for character backup files |
| `szNoticeURL[256]` | `char[]` | URL for the login notice page |
| `PresentLevel` | `int` | Level at which the server gives auto level-up gift items |
| `UseRecorMemory` | `int` | Force-set to `TRUE` in `rsRefreshConfig()` — always uses heap record buffer |
| `PotionMonitor` | `int` | Force-set to `TRUE` in `rsRefreshConfig()` — server always validates potion counts |
| `ServerInventoryMode` | `int` | Force-set to `TRUE` in `rsRefreshConfig()` — server always checks inventory |

---

## The `STG_AREA` Class (Stage Area / Map Instance)

Defined in `src/server/onserver.h:130`.  Up to `STAGE_AREA_MAX=64` instances are kept in the global `StageArea[]` heap array (allocated in `InitAll()` at `OnSever.cpp:11127`).  Each represents one loaded map/stage on the server.

Key fields:

| Field | Type | Meaning |
|-------|------|---------|
| `lpStage` | `smSTAGE3D*` | Loaded 3-D stage geometry |
| `lpField` | `sFIELD*` | Field metadata (NPC lists, spawn configs) |
| `StartPoint[STG_START_POINT_MAX]` | `STG_START_POINT[200]` | Valid respawn coordinates |
| `StartPointCnt` | `int` | Count of active start points |
| `StgItems[STG_ITEM_MAX]` | `STG_ITEMS[1024]` | Items dropped on the ground |
| `lpStageCharInfo` | `STG_CHAR_INFO*` | Array of NPC/monster definitions for this area |
| `lpCharMonster[STG_MONSTER_MAX]` | `smCHAR*[256]` | Currently alive monster instances |
| `MonsterCount` | `int` | Active monster count |
| `EvnMonster` | `int` | Event monster override flag |
| `Event_dwMonsterTime` | `DWORD` | Event monster spawn timing tick |
| `Event_lpChrMonster` | `smCHAR_INFO*` | Event monster character template pointer |
| `Event_MonsterPercentage` | `int` | Event monster spawn chance percentage |
| `dwActiveMode` | `DWORD` | Active-mode flags (`spp`, `spc` usage) |
| `TransCharFixed[FIX_CHAR_MAX]` | `smTRNAS_PLAYERINFO[100]` | Fixed-position NPCs (store keepers, quest NPCs) |
| `rsMonsterList` | `rsSTG_MONSTER_LIST` | Monster respawn scheduling list |
| `FieldNightDay` | `DWORD` | Day/night cycle state for this stage |
| `szStartPointFile[64]` | `char[]` | Path to the start point save file |
| `szCharFixedFile[64]` | `char[]` | Path to the fixed character (NPC) save file |
| `szCharMonsterFile[64]` | `char[]` | Path to the monster definition file |

Key methods:

| Method | Behavior |
|--------|----------|
| `LoadStage(char*)` | Loads the `.smd` binary stage and field files |
| `OpenMonster(STG_CHAR_INFO*, int)` | Spawns a monster instance from a template |
| `Main()` | Per-frame AI/spawn tick called by `srAutoPlayMain()` every iteration (`OnSever.cpp:9763`) |
| `SetStartPosChar(smCHAR*)` | Assigns a respawn point to a character |
| `AddItem(psITEM*, int,int,int)` | Drops an item on the ground |
| `FindItem(int,int,int)` | Searches `StgItems[]` by coordinate |
| `DeleteItem(int,int,int)` | Removes a ground item |
| `SendStgItem(rsPLAYINFO*)` | Sends all ground items to a newly-entering player |
| `LoadStartPoint(char*)` / `SaveStartPoint(char*)` | Persists respawn point lists to files |
| `FindStartPoint(int,int)` | Nearest start point lookup |
| `OpenNpc(smTRNAS_PLAYERINFO*)` | Spawns a fixed NPC character |
| `AddMonTable(smCHAR*)` / `DeleteMonTable(smCHAR*)` | Maintains the `lpCharMonster[]` tracking table |

---

## Server Main Loop

The server tick timer fires every 100ms (via `SetTimer(hwnd, 0, 100, NULL)` at `OnSever.cpp:11148`).  The `WM_TIMER` handler (`OnSever.cpp:26590`) updates `dwPlayServTime` and calls `srPlayMain()`.

```
WM_TIMER (every 100ms)
└── srPlayMain()  [OnSever.cpp:10997]
    ├── EnterCriticalSection(cSerSection)
    ├── FrameSkipTimer loop (static fps=70, FpsTime=14ms/tick, max 140 iterations):
    │   ├── srAutoPlayMain()   [if AutoPlayServer]  — monster AI, stage ticks
    │   ├── srAutoTransPlay()                        — player position broadcast
    │   └── srBillingMain()    [if LoginServer]     — billing period checks
    └── LeaveCriticalSection(cSerSection)

Every ~16 WM_TIMER cycles (512 ticks):
    ├── CheckLostTransThread()
    ├── Recount PlayerCount
    ├── DisplayMessage()       — update window title stats
    ├── EventMonsterTime()
    └── time(&tServerTime)

Every ~6–7 minutes (4096 ticks):
    └── bSql_RecordCurrency()  — flush currency audit data to DB
```

`cSerSection` is the single global `CRITICAL_SECTION` (`onserver.h:241`) that serializes all game-state mutations.  The billing SQL thread uses its own `cLogSqlSection`.

### `srAutoPlayMain()` — Monster/NPC AI Tick (`OnSever.cpp:9719`)

Runs the monster AI step every 4 game ticks (controlled by `(srAutoPlayCount&3)==0`).  Iterates `chrAutoPlayer[AUTOPLAYER_MAX]` (max 2048 monster/NPC slots).  Calls `srAutoCharMain()` for active characters where `NearPlayCount > 0` or the monster is in DEAD state or has an event code.  After the character loop, iterates all `StageArea[cnt].Main()` for each loaded stage (`OnSever.cpp:9761`).

Every 0x3FF (1023) ticks also recalculates the in-game hour for day/night transitions.

### `srAutoTransPlay()` — Player State Broadcast (`OnSever.cpp:10298`)

Interleaves iterations over `rsPlayInfo[CONNECTMAX]` using bit-striped offsets to spread CPU load across ticks:
- `AutoPlayServer` path: strides by 0x40 per tick (`cnt+=0x40`, start = `srAutoTransCounter & 0x3F`), calls `srTransPlayData()` and `rsSendGameServerExp()` per player.
- `UserPlayServer` path: strides by 0x20 per tick (`cnt+=0x20`, start = `srAutoTransCounter & 0x1F`), calls `srTransPlayUserData()` per player.

Players with `dwLastRecvTime` older than `OVER_TRANS_TIME=1500ms` are skipped (timeout detection).

### Connection Lifecycle

```
TCP accept → ConnectPlayer() [netplay.cpp:5723]
           → if (ServerMode) Serv_ConnectPlayer() [OnSever.cpp:26050]
               → EnterCriticalSection(cSerSection)
               → AddNewPlayInfo(lpsmSock)  [OnSever.cpp:11251]
                   - Scans rsPlayInfo[] for empty slot (first slot where lpsmSock==0)
                   - Counts same-IP connections; limit 32, else disconnect unless SystemIP
                   - Checks ShutDownFlag (reject non-admin IPs during shutdown)
                   - Sets lpsmSock->ExtData1 = &rsPlayInfo[cnt]  [OnSever.cpp:11300]
                   - Initialises anti-cheat state (GameGuard, XTrap, XignCode if compiled)
                   - Initialises rsPLAYINFO fields to zero/defaults
               → LeaveCriticalSection(cSerSection)

Client sends login packet → rsRecordBase->RecvRecordDataFromClient() [OnSever.cpp:21740]
                         → SQL login → bSql_LogOn() via LogSql queue
                         → Billing validation (OpenLive or direct SQL)

Client disconnects → DisconnectPlayer() [netplay.cpp:5761]
                  → if (ServerMode) Serv_DisconnectPlayer() [OnSever.cpp:26135]
                      → EnterCriticalSection(cSerSection)
                      → PlayerCount--
                      → Save character data to disk
                      → bSql_Logout() via async LogSql queue
                      → DisconnectPartyUser()
                      → Clear rsPlayInfo[cnt].lpsmSock = 0
                      → LeaveCriticalSection(cSerSection)
```

The maximum player limit is enforced at `AddNewPlayInfo()`: `rsGetUserCounter(PlayerCount) >= rsConnectUserLimit` → sends `smTRANSCODE_FAILCONNECT` and closes.  Default `rsConnectUserLimit = 800` (`OnSever.cpp:689`); overridden by `rsSERVER_CONFIG.ConnectUserMax` (`OnSever.cpp:1443`).

`PlayerCount` is recounted every 512 WM_TIMER cycles by scanning `rsPlayInfo[].lpsmSock != 0` (`OnSever.cpp:26618`).

---

## Party System

Party logic lives in `src/server/PartySever.cpp`.  All state is embedded directly in the two participants' `rsPLAYINFO` objects — there is no separate party struct.

**Party state machine:**

```
PARTY_STATE_NONE (0)     — not in a party
PARTY_STATE_MASTER (1)   — party leader; holds lpPartyPlayers[0..5] and manages broadcasts
PARTY_STATE_MEMBER (2)   — member; lpPartyMaster points to the master's rsPLAYINFO
```

**Formation sequence:**
1. Player A requests a party → server calls `A.CreateParty(&B)`.  `A.dwPartyInfo = MASTER`, `B.dwPartyInfo = MEMBER`, both `lpPartyMaster = &A`.
2. `UpdatePartyPlayer()` sends `TRANS_PARTY_USERS` (opcode `0x484700A0`) to every slot in `lpPartyPlayers[]`.
3. Subsequent joins call `lpPartyMaster->JoinPartyPlayer(&C)`.

**Disbanding / leaving:**
- Master leaves: `ReleaseParty()` sets all members to `PARTY_STATE_NONE`.
- Member leaves: `DisconnectPartyUser()` / `SecedeParty()` removes from the master's slot list and calls `UpdatePartyPlayer()`.
- Member reconnects with a new socket: `ChangePartyPlayer(oldInfo, newInfo)` swaps the pointer in the master's table.

**Party EXP and gold:**
- `GetPartyExp(smCHAR*, rsPLAYINFO*)` distributes experience among party members weighted by level average (`PartyLevelAverage`).  `PartySever.cpp:462`
- `GetPartyMoney(sITEMINFO*, rsPLAYINFO*)` distributes dropped gold.  `PartySever.cpp:565`

---

## Bless Castle Siege

The Bless Castle subsystem is tracked in the global `rsBlessCastle` struct declared at `onserver.h:260` and defined in `OnSever.cpp`:

| Field | Type | Meaning |
|-------|------|---------|
| `CastleMode` | `int` | Current siege phase (0=idle, others=active phases) |
| `dwMasterClan` | `DWORD` | Clan code of the castle owner |
| `DefenceLevel` | `int` | Defence upgrade level |
| `Tax` / `NextTax` | `int` | Current and pending tax rate (% of shop transactions) |
| `dwBattleOverTime` | `DWORD` | Server tick when the battle ends |
| `SoulFountain_PotionCount` | `int` | Potions granted by the Soul Fountain NPC |
| `dwSoulFountainTime` / `dwSoulFountainTime2` | `DWORD` | Soul Fountain activation/deactivation ticks |
| `lpAttackDamageList` | `ATTACK_DAMAGE_LIST*` | Per-attacker damage leaderboard |
| `bCrystalSolderCount[4]` / `bCrystalTowerCount[4]` | `char[4]` | Counts of living crystal soldiers / crystal towers |
| `lpChar_ValhallaTower` | `smCHAR*` | Pointer to the Valhalla Tower NPC |
| `BlessCastleSetup` | `smTRANS_BLESSCASTLE` | Network transfer struct for siege status broadcast |
| `ClanTop10` | `rsUSER_LIST_TOP10` | Top 10 clan damage leaderboard |
| `TimeSec[2]` | `short[2]` | `[hour, minute]` of siege start time |
| `SelectedSkill` | `int` | Currently selected castle skill |

Hard-coded spawn coordinates for soldiers and towers are in `src/server/BlessCastle.h`.  Castle info persists to disk via `rsSaveCastleInfo()` / `rsInit_Castle()`.

---

## Event/Spawn System

### `rsEVENT_SPAWN` Class (`src/server/svrEventSpawn.h`)

One instance per stage area: `rsEventSpawn[STAGE_AREA_MAX]` (`svrEventSpawn.cpp:45`).

| Field | Meaning |
|-------|---------|
| `dwOpenTime` | Tick when this event wave opened |
| `dwEventPlayTime` | Tick when gameplay phase started |
| `dwSpawnTime` | Last spawn tick |
| `dwBossTime` | Tick when boss monster appears |
| `EventFlag` | Active/inactive flag |
| `EventCondition` | Current phase/condition index |
| `lpStageArea` | Owning `STG_AREA*` |
| `FieldCode` | Which map this event is on |

Methods:
- `Main()` — called each frame, manages wave timing and progression.
- `InitCoreMonster(sHCORE_MONSTER*)` — resolves monster names to `smCHAR_INFO*` pointers from the loaded monster table.  `svrEventSpawn.cpp:54`
- `OpenCoreMonster(smCHAR_INFO*, int, int)` — spawns a monster at given world coordinates.
- `OpenCoreMonsters(sHCORE_MONSTER*, int, int, int)` — spawns a randomized group.
- `KillMonstersAll()` — kills all living event monsters.
- `Event_KillMonster(rsPLAYINFO*, smCHAR*)` — called when a player kills a monster; advances event conditions.
- `Order(rsPLAYINFO*, char*)` — processes a chat command for the event.

### `rsEVENT_SPAWN` vs. `svrEventGame.h`

- `svrEventSpawn` handles the recurring wave-spawn Hardcore events (defined per-language in `Set_EventSpawn.h`).
- `svrEventGame.h` handles one-off seasonal events triggered by proximity and chat messages (e.g. "State Init" event where players say a specific phrase near an NPC to receive an item via the post-box system).  This is `#include`d directly into `OnSever.cpp`.

### Hardcore Event Struct (`onserver.h:345`)

```cpp
struct _sHCORE_MONSTER {
    char        szName[32];       // monster name string
    smCHAR_INFO *lpCharInfo;      // resolved at Init time
    int         perCount;         // cumulative weight for this monster type
};

struct sHCORE_MONSTER {
    _sHCORE_MONSTER hCoreMonster1..4;    // wave monster types (4 variants)
    _sHCORE_MONSTER hCoreMonsterBoss;    // boss wave
    int PerCount;     // sum of all perCount weights (typically 100)
    int StartHour;    // hour of day the event starts (e.g. 10 = 10AM)
    int State;        // current round state
    int MaxMonster;   // monsters per spawn batch
    int DelayTime;    // seconds before next batch spawns
};
```

Up to `hCORE_ROUND_MAX=9` rounds per event, with `rsHARDCORE_COUNT_END=8` rounds before the final wave.

### Language-Specific Event Spawn Configuration

`src/server/Set_EventSpawn.h` dispatches to per-language files.  Only two are present in this repository:

- `src/Language/English/E_Set_EventSpawn.h` — English/overseas config:
  - Field 42, coordinates `{ -3647, -46307 }`, range 350.
  - `EVENTSPAWN_PLAYING_TIME = 15` (minutes), `EVENTSPAWN_OPEN_TIME = 60` (minutes).
  - Wave monsters: 45% type1 / 30% type2 / 20% type3 / 5% type4, `PerCount=100`, `StartHour=10`, `MaxMonster=3`, `DelayTime=10`.
  - Boss rounds: 4 rounds defined with distinct boss monster sets.

- `src/Language/Japanese/J_Set_EventSpawn.h` — identical structure with Japanese locale monster names.

Korean, Chinese, and Taiwan configs (`K_Set_EventSpawn.h`, `C_Set_EventSpawn.h`, `T_Set_EventSpawn.h`) are referenced in `Set_EventSpawn.h` but absent from the repository — confirmed not present anywhere under `src/Language/Korean/`, `src/Language/Chinese/`, `src/Language/taiwan/`, or any other path. They were either never committed or removed before this source tree was exported.

### BabelPlayField Dungeon Event Triggering Logic

**Globals** (defined `OnSever.cpp:767–768`, externs at `onserver.h:246–247`):

```cpp
DWORD  dwBabelPlayTime = 0;   // server tick (GetCurrentTime()) when Babel field opened; 0 = not active
int    BabelPlayField  = -1;  // FieldCode of the active Babel stage; -1 = not active
```

**Trigger** — `rsOpenBossMonster()` (`OnSever.cpp:17495`):

Called when a boss monster is about to be spawned into a stage area.  The Babel-specific path fires when the boss's `dwCharSoundCode == snCHAR_SOUND_BABEL` AND `lpStgArea->lpField` is non-null (`OnSever.cpp:17503–17504`).

1. If `dwBabelPlayTime > dwPlayServTime` (Babel already active), the function returns `FALSE` immediately — no second Babel is allowed (`OnSever.cpp:17507–17509`).
2. Spawn coordinates are fixed per field: if `lpStgArea->lpField->FieldCode == rsBABEL_FIELD (27)`, the boss is placed at `(50172, 0, 13193)` (world units × `fONE`); otherwise (second Babel field) at `(37086, 0, 26425)` (`OnSever.cpp:17513–17524`).
3. `BabelPlayField` is set to `lpStgArea->lpField->FieldCode` (`OnSever.cpp:17527`).
4. All currently-alive monsters in the area are put into a stun state for `16*8 = 128` ticks (~8 seconds) (`OnSever.cpp:17531–17537`).
5. `dwBabelPlayTime` is set elsewhere in the same function (after the boss is actually spawned) to record when the event started.

**Client notification** — within the area's per-player play-data loop (`OnSever.cpp:9925–9934`):

```cpp
if ( lpPlayInfo->Position.Area == BabelPlayField && dwBabelPlayTime > dwPlayServTime ) {
    // append smTRANS_COMMAND to the outgoing PLAYDATAGROUP packet
    lpTransCommand->code   = smTRANSCODE_PLAY_COMMAND;
    lpTransCommand->WParam = lpPlayInfo->dwObjectSerial;
    lpTransCommand->LParam = smCOMMAND_PLAY_BABEL;    // 0x200
    lpTransCommand->SParam = BabelPlayField;
    lpTransCommand->EParam = 0;
}
```

Every player in the Babel field receives an inline `smTRANS_COMMAND` in the next `PLAYDATAGROUP` packet (`smTRANSCODE_PLAY_COMMAND`, opcode `0x48470018`) carrying `LParam = smCOMMAND_PLAY_BABEL (0x200)` and `SParam = BabelPlayField`.  The client uses this to trigger the Babel-start audio/visual event.

---

## Anti-Cheat and Security (HackTrap)

### Client Executable Verification (`ClientFuncPos`)

`src/server/ClientFuncPos.cpp` maintains a table of `CLIENT_FUNC_POS_MAX=8` versions of `TRANS_CLIENT_FUNPOS`:
- A `FuncBox/` directory on the server stores `.dat` files (one per client version).
- At login the server sends a random function address to the client via `rsSendFuncMemToClient()`.
- Client returns the memory checksum; server validates with `rsCompClientFuncMem()` / `rsCompClientFuncMem2()`.
- Failure increments `FuncChkFailCount1/2` and sets bits in `dwFuncChkErrorFlag`.
- Players with non-zero `dwFuncChkErrorFlag` are disconnected at the next `smTRANSCODE_RECORDDATA` packet (`OnSever.cpp:21715–21723`).

### HackTrap Field-NPC Validation (`HackTrap.h`)

`rsHackTrap_FieldNPC[51]` maps each field index (0–50) to an OR of `sinNPC_*` flags (`sinNPC_SHOP`, `sinNPC_MIX`, `sinNPC_WARE`, `sinNPC_SKILL`, `sinNPC_FORCE`, `sinNPC_SMELTING`, `sinNPC_MANUFACTURE`).  The server checks whether the player's current field allows the NPC service being accessed.  Fields 3 and 21 are major town hubs; most field indices are `0` (no NPC services).

### Speed-Hack Detection

- `dwLastRecvTime` / `dwLastAttackTime` / `dwAttackTime` on `rsPLAYINFO` track timing of movement and attack packets.
- `BefUserPacketLoop` vs. `UserPacketLoop` counts packets per second; excess triggers `msg5100` ("Too many packets") logging and potential disconnect.
- Log macro `msg1200` ("Speed Hack") is emitted when time deltas are impossible.
- Players with stale `dwLastRecvTime` (> `OVER_TRANS_TIME=1500ms` ago) are skipped in `srAutoTransPlay()`.

### Damage Packet Encryption (`svr_Damage.h` / `Svr_Damge.cpp`)

Attack damage packets are XOR-encrypted with a per-session key pair (`dwDamagePacketKey[2]` for receive, `dwDamagePacketKey2[2]` for send).  Functions:
- `rsSetDamagePacketKey()` (`Svr_Damge.cpp:5582`) — generates and distributes the key.
- `rsDecodeDamagePacket()` (`Svr_Damge.cpp:5767`) — decodes an incoming encrypted packet.
- `rsEncodeDamagePacket()` (`Svr_Damge.cpp:5794`) — encodes an outgoing packet.
- `dm_GetDamgeChkSum()` / `dm_GetRangeDamgeChkSum()` — checksums for tamper detection.
- `rsRecordDamageError()` (`Svr_Damge.cpp:5849`) — logs bad packets to the hack log file.

### Log Files

Server logs are written to the `LogFile/` directory (path: `HackLogDirectory = "LogFile"`, referenced in `OnSever.cpp`).  File naming follows the patterns in `serverlog.h` / `E_serverlog.h`:
- Hack log: `LogFile/YYYY-MM.log` (Korean) or `LogFile/YYYY-M.log` (English)
- Gold hack: `LogFile/(Gold)YYYY-M.log`
- Item hack: `LogFile/(Item)YYYY-M.log`
- Aging: `LogFile/(Aging)YYYY-M.log`
- Mix/craft: `LogFile/(Mix)YYYY-M.log`
- Bless Castle: `LogFile/(BlessCastle)YYYY-M.log`
- Character delete: `LogFile/(Delete Character)YYYY-M.log`
- Black user (ban): `LogFile/(Black User)YYYY-M.log`

The `RecordHackLogFile()` function (`onserver.h:398`) dispatches based on the `WParam` code in the `smTRANS_COMMAND` struct passed to it.

### Anti-Cheat Guards

Third-party anti-cheat SDKs are conditionally compiled:
- **nProtect GameGuard**: `#ifdef _npGAME_GUARD_AUTH` — mutual auth via `CCSAuth::Init()` and periodic `npGAME_GUARD_AUTH_INFO` verification.
- **XTrap v4**: `#ifdef _XTRAP_GUARD_4_SERVER` — session buffer `XTRAPCS_SESSION_BUF` in `rsPLAYINFO`; packets `smTRANSCODE_XTRAP_PACKET` (`0x48470300`).
- **XignCode**: `#ifdef _XIGNCODE_SERVER` — `XIGNCODE_TempData` in `rsPLAYINFO`; packet `smTRANSCODE_XIGNCODE_PACKET` (`0x48470400`).

### Temporary login block

`RecordHackLogFile` registers the account in the block list for 21 minutes for
every report with a code below 1000 except 99, unless the session already has a
`BlockTime` (`OnSever.cpp:28479`). Many other detections register their own
durations, up to permanent (`0x7FFFFFFF`). `rsAddBackListID`
(`OnSever.cpp:29326`) divides the duration by a positive `*BLOCK_LEVEL`,
multiplies it by the absolute value of a negative one, and registers nothing
when `*BLOCK_LOGOUT` is set (`app/config/fileread.cpp:1513–1523`).

The list is the in-memory `srBlackList` (400 entries), mirrored by
`BlackUser\<id>.bur` files in the server directory. The first registration after
a start deletes every `.bur` file, so a restart clears the list.
`rsCheckBackListID` (`OnSever.cpp:29387`) releases expired entries and also any
entry whose file was deleted: deleting `BlackUser\<id>.bur` unblocks the
account without a restart. While listed, `LogAccountThreadProc` refuses the ID
with `smTRANSCODE_FAILCONNECT` `WParam = 0` (shown as "cannot connect") unless
the connection comes from an admin IP (`OnSever.cpp:26593`).

The character save (`smTRANSCODE_RECORDDATA`) reports only a detected crack
(`CrackWarning`, code 2000, `OnSever.cpp:21705`). It does not check character
stats against fixed limits: stats grow with the level cap and new items, and the
former limits (defence 5000, absorption 200, maximum damage 2000, reported as
code 100) blocked legitimate characters for 21 minutes after every save.

---

## Billing / SQL Interface

### Asynchronous Logging Queue (Primary Path)

`DllServer.h` / `DllServer.cpp` wrap the billing DLL (`SQL.DLL`, loaded by `LoadLibrary("SQL")`) with three FIFO queues.  All queue entries are `sLOG_SQLDATA` structs indexed as ring buffers.

**Login/session queue** (`LOG_SQL_BUFF_MAX=2048`, `DllServer.cpp:94`):
- Producer: `RecordLogSql()`, `bSql_LogOn()`, `bSql_Logout()`, `bSql_PCUse()`, etc.
- Consumer: dedicated `hLogSqlThread` thread (`LogSqlDataThreadProc`, `DllServer.cpp:521`).
- Ring buffer allocated in `InitLogSql()` (`DllServer.cpp:1041`).
- Loss counter: `LogSqlLossCount` (incremented when `LogSqlDataCount-LogSqlSendCount >= LOG_SQL_BUFF_LIMIT`).
- The thread calls the DLL function pointers (e.g. `SQLLogon`, `SQLLogout`, `PCUse`) loaded from `SQL.DLL`.

**Item log queue** (`LOG_ITEM_QUE_MAX=1024`, `DllServer.h:120`):
- Producer: `b_PushLogItemQue(type, size, data)`.
- Consumer: `b_PopLogItemQue()`.
- Loss counter: `b_SqlGetItemLossCount()`.

**Event log queue** (`LOG_EVENT_QUE_MAX=256`, `DllServer.h:128`):
- Producer: `b_PushLogEventQue(type, size, data)`.
- Consumer: `b_PopLogEventQue()`.

These queues decouple game logic from potentially slow ODBC/DLL calls.

### Direct ODBC (`Gamesql.h`, `USE_NEW_SQLFUNCTIONS` + `_W_SERVER`)

When `USE_NEW_SQLFUNCTIONS` is defined, two additional ODBC classes are initialized in `InitAll()`:

```cpp
sqlAccountDb.Initialize(rsServerConfig.szServerName, "AccountDB");
sqlClanDb.Initialize(rsServerConfig.szServerName, "ClanDB");
```

`ACCOUNTDB` (inherits `SQLDATA_BASE`) provides:
- `SQLLogon()` / `SQLLogout()` — **stub functions** in `src/server/gameSQL.cpp:259` and `269`; both `return 0` immediately. The actual billing authentication is performed by `BillSql.SQLLogon` / `BillSql.SQLLogout` function pointers loaded from `SQL.DLL` (source absent from repo). Stored procedure names in the SQL server cannot be determined from the available source.
- `EventSQLLogon()` / `EventSQLLogout()` — event-billing variants, also stubs returning 0 (`gameSQL.cpp:264, 274`).
- `CharLog()` / `CharRecordLog()` — character creation/deletion records.
- `WithSODRecordRanks()` — Seal of Destruction leaderboard insert.
- `UserStar()` / `UserStarRecord()` — star points update.
- `Contribution()` / `ClanMoney()` — donation and clan currency records.
- `EventJoin()` — event participation recording.
- `SiegeMoney()` / `SiegeMoneyTax()` — Bless Castle siege economic logging.
- `PollRecord()` — public poll recording.
- `IPRecord()` / `IPRecordTime()` — PC-bang IP tracking.
- `URSLoginIP()` / `URSLogoutIP()` — User Registration System (URS) for overseas publishers.
- `GetExpGameTime()` — time-limited EXP system (Vietnam-specific).

`CLANDB` (inherits `SQLDATA_BASE`) provides:
- `GetTicket()`, `ClanUserTicket()` / `ClanUserTicKets()`, `ClanPointInsert()`, `ClanUserMarkNum()`, `GetClanSubIDX()`.

---

## OpenLive Billing Integration (`openlive.cpp`)

`RecvOpenLivePacket(smWINSOCK*, void*)` handles packets with code `smTRANSCODE_OPENLIVE = 0x38000000`.

| `OpenLiveCode` | Action |
|----------------|--------|
| `1` | Session ticket resolution: finds the online player by ID (`dwCode_ID` hash match then `lstrcmpi`), updates `GpCode`, `GpType`, `UsePeriod`, `DisuseDay`, `Bl_RNo`, `szGuid`, calls `srDisplayBillingTime()`.  (`openlive.cpp:40`) |
| `2` | Billing queue change request: calls `bSql_ChangeUserIdGpCodeGame()`.  (`openlive.cpp:83`) |
| `100428` | Admin: clear all admin IPs and add a wildcard (0x00000000 / 0xFFFFFFFF) — allows all IPs as admin.  Requires magic code `720417` in `UserID` field.  (`openlive.cpp:97`) |
| `100418` | Admin: add a specific IP range to `rsServerConfig.AdminIP[]`.  Requires magic code `720417`.  (`openlive.cpp:106`) |
| `100438` | Admin: trigger `rsShutDown()` — requires magic code `720417` AND that `lpsmSock->szIPAddr` matches `DisuseDay` field value.  (`openlive.cpp:115`) |

---

## Server Shutdown

`rsShutDown()` (`onserver.h:427`) begins a graceful shutdown:
1. Sets `ShutDownFlag = TRUE` and `ShutDownLeftTime` in `OnSever.cpp:537-538`.
2. Periodic countdown shown in the server window via `DisplayMessage()`.
3. After the countdown, `AddNewPlayInfo()` checks `ShutDownFlag` and rejects non-admin connections.
4. All character data is flushed and `bSql_ServerDown()` is called.
5. The process exits.

`rsShutDown()` also fires automatically if `GetCurrentTime()` overflows (32-bit wraparound detected in WM_TIMER at `OnSever.cpp:26595`).

The window title and status display use `Svr_DisplayMode` (`OnSever.cpp:191`) to cycle between different informational panels (player counts, SQL queue sizes, billing stats).

---

## Key Global Variables (Server Side)

| Variable | Type | Declared at | Meaning |
|----------|------|-------------|---------|
| `rsPlayInfo` | `rsPLAYINFO*` | `OnSever.cpp:804` | Heap array of `CONNECTMAX` player slots; allocated in `Server_AllocMemory()` (`OnSever.cpp:1371`) |
| `rsServerConfig` | `rsSERVER_CONFIG` | `onserver.h:235` | Server configuration (loaded from `hotuk_server.ini`) |
| `StageArea` | `STG_AREA*` | `onserver.h:232` | Heap array of `STAGE_AREA_MAX=64` stage instances; allocated in `InitAll()` (`OnSever.cpp:11127`) |
| `chrAutoPlayer` | `smCHAR*` | `onserver.h:236` | Heap array of `AUTOPLAYER_MAX=2048` monster/NPC characters; allocated in `Server_AllocMemory()` |
| `chrMonsterList` | `smCHAR_INFO*` | `OnSever.cpp:802` | Loaded monster template table (`CHR_MONSTER_MAX=400`) |
| `chrMonInfoList` | `smCHAR_MONSTER_INFO*` | `OnSever.cpp:803` | Loaded monster AI parameter table |
| `dwPlayServTime` | `DWORD` | `onserver.h:234` / `OnSever.cpp:709` | Server tick in ms (`GetCurrentTime()`); updated each `WM_TIMER` |
| `tServerTime` | `time_t` | `onserver.h:244` | Wall-clock server time; updated every 512 ticks |
| `cSerSection` | `CRITICAL_SECTION` | `onserver.h:241` / `OnSever.cpp:503` | Main game-state lock |
| `cLogSqlSection` | `CRITICAL_SECTION` | `DllServer.cpp:78` | SQL queue lock (separate from `cSerSection`) |
| `Server_SqlReady` | `int` | `onserver.h:239` | SQL connection readiness flag |
| `PlayerCount` | `int` | `OnSever.cpp:659` | Raw socket count (recounted periodically, includes system connections) |
| `rsConnectUserLimit` | `int` | `OnSever.cpp:689` | Effective player limit (default 800) |
| `ShutDownFlag` | `static int` | `OnSever.cpp:537` | Server shutdown in progress |
| `rsBlessCastle` | `rsBLESS_CASTLE` | `onserver.h:293` (extern) | Bless Castle siege state |
| `CurrencyLog` | `rsCURRENCY_LOG` | `onserver.h:308` (extern) | Accumulated gold flow counters for periodic DB flush |
| `LoginServer` | `int` | `OnSever.cpp:744` | This process handles billing; set `TRUE` when login thread spawns |
| `AutoPlayServer` | `int` | `OnSever.cpp:745` | This process runs monster AI; set from `rsServerConfig.AutoPlayer` |
| `UserPlayServer` | `int` | `OnSever.cpp:746` | This process serves players; set `TRUE` on first `TRANSPLAYDATA` |
| `rsEventSpawn[]` | `rsEVENT_SPAWN[64]` | `svrEventSpawn.cpp:45` | Per-area event spawn controllers |
| `dwBabelPlayTime` | `DWORD` | `OnSever.cpp:767` (extern at `onserver.h:246`) | Server tick when Babel field opened |
| `BabelPlayField` | `int` | `OnSever.cpp:768` (extern at `onserver.h:247`) | Field index of active Babel dungeon (default -1) |
| `dwKelvezuPlayTime` | `DWORD` | — (extern at `onserver.h:249`) | Server tick when Kelvezu field opened |
| `KelvezuPlayField` | `int` | — (extern at `onserver.h:250`) | Field index of active Kelvezu dungeon |
| `DebugServerMode` | `int` | `OnSever.cpp:785` | Debug build or test server mode enabled |
| `ServerMode` | `int` | `OnSever.cpp:520` | `TRUE` in the server process; routes `ConnectPlayer` → `Serv_ConnectPlayer` |
| `dwConnectCount` | `DWORD` | `OnSever.cpp:812` | Global monotonic connection counter; incremented per accepted connection |

---

## Field Code Constants (`onserver.h`)

| Constant | Value | Meaning |
|----------|-------|---------|
| `rsSOD_FIELD` | 30 | Seal of Destruction dungeon field |
| `rsSOD_VILLAGE` | 9 | SOD staging village field |
| `rsBABEL_FIELD` | 27 | Babel Tower field |
| `rsKELVEZU_FIELD` | 36 | Kelvezu (demon king) field |
| `rsMOKOVA_FIELD` | 38 | Mokova field |
| `rsCASTLE_FIELD` | 33 | Bless Castle field |
| `rsACTION_FIELD` | 39 | Action/arena field |
| `QUEST_ARENA_FIELD` | 32 | Quest arena field |

---

## `WHERE_*` Audit Codes (`onserver.h`)

Passed as the second argument to `AddServerMoney()` / `SubServerMoney()` to identify the economic transaction source in logs:

| Constant | Value | Meaning |
|----------|-------|---------|
| `WHERE_LOAD_PLAYER` | 100 | Character load |
| `WHERE_THROW_ITEM` | 120 | Item dropped |
| `WHERE_GET_ITEM` | 130 | Item picked up |
| `WHERE_BUY_ITEM` | 200 | Shop purchase |
| `WHERE_BUY_POTION` | 210 | Potion purchase |
| `WHERE_SELL_ITEM` | 220 | Item sold to shop |
| `WHERE_TRADE` | 300 | Player-to-player trade |
| `WHERE_PERSONAL_SHOP` | 320 | Personal shop transaction |
| `WHERE_AGINGITEM` | 400 | Enchanting fee |
| `WHERE_CRAFTITEM` | 420 | Crafting fee |
| `WHERE_FORECORB` | 440 | Force Orb fee |
| `WHERE_LEARNSKILL` | 460 | Skill learning fee |
| `WHERE_WARPGATE` | 470 | Warp gate fee |
| `WHERE_OPEN_WAREHOUES` | 500 | Warehouse storage fee |
| `WHERE_GIFT_EXPRESS` | 600 | Mail delivery fee |
| `WHERE_STAR_POINT` | 620 | Star point transaction |
| `WHERE_CLAN_MONEY` | 630 | Clan treasury |
| `WHERE_GIVE_MONEY` | 640 | Charitable donation |

---

## Premium Item Time Constants (`onserver.h`)

Premium items (`PrimeItem`) are time-based consumables.  Server stores expiry ticks in the corresponding `dwTime_PrimeItem_*` fields of `rsPLAYINFO`.

| Constant | Seconds | Meaning |
|----------|---------|---------|
| `PRIME_ITEM_TIME_THIRDEYES` | 86400 | 1-day Third Eyes (sight buff) |
| `PRIME_ITEM_TIME_EXPUP` | 86400 | 1-day EXP boost |
| `PRIME_ITEM_TIME_THIRDEYESx7` | 604800 | 7-day Third Eyes |
| `PRIME_ITEM_TIME_EXPUPx7` | 604800 | 7-day EXP boost |
| `PRIME_ITEM_TIME_VAMPCUSPID` | 10800 | 3-hour Vampric Cuspid |
| `PRIME_ITEM_TIME_MANARECHARG` | 10800 | 3-hour Mana Recharging |
| `PRIME_ITEM_TIME_VAMPCUSPIDx2` | 86400 | 1-day Vampric Cuspid |
| `PRIME_ITEM_TIME_MANARECHARGx2` | 86400 | 1-day Mana Recharging |
| `PRIME_ITEM_TIME_PACKAGE1` | 10800 | Bronze package (3h) |
| `PRIME_ITEM_TIME_PACKAGE2` | 86400 | Silver package (24h) |
| `PRIME_ITEM_TIME_PACKAGE3` | 604800 | Gold package (7 days) |
| `PRIME_ITEM_TIME_PACKAGE4` | 2592000 | Ultra package (30 days) |
| `PRIME_ITEM_TIME_PACKAGE5` | 3600 | EXP boost 100% package (1h) |

---

## `rsRECORD_DBASE` — File-Based Character Save/Load

**Definition**: `src/persistence/characters/record.h:202–246`; **implementation**: `src/persistence/characters/record.cpp`.  
**Role**: Owns the complete file-based character persistence protocol.  Every `rsPLAYINFO` session holds a pointer `lpRecordBase` (`smPacket.h:1177`) to an `rsRECORD_DBASE` instance.

### Fields (`src/persistence/characters/record.h:203–208`)

| Field | Type | Meaning |
|-------|------|---------|
| `TransRecordData` | `TRANS_RECORD_DATA` | The in-memory save blob: header + `smCHAR_INFO` + `sGAME_SAVE_INFO` + item list |
| `TransLastPartCount` | `int` | Fragment counter during multi-chunk transfer |
| `TransDataBlock[64]` | `BYTE[64]` | Bitmask tracking which 64-byte blocks have been received |
| `dwRecordTime` | `DWORD` | Server tick of the last save |
| `dwNextRecordTime` | `DWORD` | Server tick at which the next periodic save is due |

### `TRANS_RECORD_DATA` Blob Layout (`src/persistence/characters/record.h:137–155`)

```cpp
struct TRANS_RECORD_DATA {
    int  size, code;                            // packet header
    char szHeader[8];                           // magic "RECORD\0\0"
    smCHAR_INFO smCharInfo;                     // full character stats
    sGAME_SAVE_INFO GameSaveInfo;               // misc save state (quest, skills, timers)
    sTHROW_ITEM_INFO ThrowItemInfo[64];         // dropped items (up to THROW_ITEM_INFO_MAX=64)
    int  ThrowItemCount;
    int  ItemCount;                             // number of inventory items
    int  ItemSubStart;
    int  DataSize;                              // actual compressed bytes in Data[]
    BYTE Data[ sizeof(sRECORD_ITEM)*200 ];      // zlib-compressed sRECORD_ITEM array
};
```

`sRECORD_ITEM` (`record.h:23`) holds per-inventory-slot data: slot index, X/Y grid position, item position flag, and a full `sITEMINFO`.  Items are stored compressed using `EecodeCompress()` (zlib wrapper in `record.cpp`).

### Save/Load Protocol

The blob is too large for a single TCP packet (max `TRANS_BUFF_SIZE=4096` bytes).  It is fragmented into `TRANS_RECORD_DATAS` chunks (max payload `TRANS_RECORD_LEN = smSOCKBUFF_SIZE-32 = 8160` bytes, `record.h:6`):

```
Client → Server:  smTRANSCODE_INSRECORDDATA (0x48470088)  // new character insert
                  smTRANSCODE_RECORDDATA    (0x48470081)  // save: N × TRANS_RECORD_DATAS fragments
Server → Client:  smTRANSCODE_RECORDDATA    (0x48470081)  // load: N × TRANS_RECORD_DATAS fragments
Client → Server:  smTRANSCODE_RECORDRESULT  (0x48470084)  // ACK after final fragment
```

**Client side** (`MakeRecordData` → `SendRecordDataToServer`):  
1. `MakeRecordData()` populates `TransRecordData` from live `smCHAR_INFO` and inventory (`record.cpp:959`).  
2. `dwChkSum_CharInfo` is computed via `GetCharInfoCode()` (`record.cpp:1042`) and stored in `GameSaveInfo` — see note below.  
3. `SendRecordDataToServer()` splits the blob into `TRANS_RECORD_DATAS` fragments and sends each with `smTRANSCODE_RECORDDATA`.

**Server side** (`RecvRecordDataFromClient` / `SendRecordDataToClient`):  
1. Server reassembles fragments in `RecvRecordDataFromClient()` using `TransDataBlock[]` bitmask.  
2. On completion, validates the save (level check, inventory integrity), then writes the binary `.dat` file:  `CopyFile()` (backup) → `fwrite()` (atomic overwrite).  
3. To send character data to a client: `SendRecordDataToClient()` reads the `.dat` file, sets fragment count, and sends all fragments.  
4. The async save thread `RecDataThreadProc` (`record.cpp:4547`) provides a background write path — see `docs/server/database-and-sql.md`.

**`GetCharInfoCode()` checksum** (`record.cpp:490–513`): Computes a weighted byte-sum over the entire `smCHAR_INFO` struct.  The result is stored in `sGAME_SAVE_INFO::dwChkSum_CharInfo` at save time.  **The value is never read back and compared at load time anywhere in the source** — confirmed by grepping all uses of `dwChkSum_CharInfo` in `record.cpp` (lines 1042, 2377, 5162): all three are write operations.  This is a planned-but-unimplemented integrity check.

Full detail on file paths, async thread, minimum write sizes, and gotchas: `docs/server/database-and-sql.md`.

---

## Opcode Ranges Summary

| Range | Usage |
|-------|-------|
| `0x48470080`–`0x48479FFF` | Client↔Server play packets (movement, combat, item, party, skills, NPC, admin) |
| `0x50320000`–`0x503220FF` | Server→Client extended commands (damage, SOD, Bless Castle, area map, skill results) |
| `0x50320100`–`0x50320160` | Cross-server routing envelopes (DataServer, GameServer, AreaServer, AGame) |
| `0x50322000`–`0x50323FFF` | Damage/attack result, warning, admin, comic skin, SOD info |
| `0x50324000` | Area Server map update (`smTRANSCODE_AREA_SERVER_MAP`) |
| `0x50325000`–`0x50326FFF` | Smelting, manufacturing, premium items, event game, item doc |
| `0x38000000` | OpenLive billing server (`smTRANSCODE_OPENLIVE`) |

---

## Non-Obvious Conventions and Gotchas

1. **Single critical section**: All game state mutations (player connect/disconnect, AI ticks, packet handling) are serialized under `cSerSection`.  The billing SQL thread has its own `cLogSqlSection`.  There is no per-area or per-player locking — contention on `cSerSection` is the primary performance bottleneck.

2. **Packet opcode namespaces**: Client-to-server packets use the `0x484700xx` and `0x484780xx` prefix groups. Server-to-client extended use `0x50320xxx`–`0x50326xxx`.  Cross-server routing packets use `0x50320100`–`0x50320160`.  The billing server uses `0x38000000`.

3. **`smWSock` array vs. `rsPlayInfo` array**: `smWSock[CONNECTMAX]` (in `smwsock.h:231`) holds socket objects; `rsPlayInfo[CONNECTMAX]` holds player state.  They share the same index: `smWSock[i].ExtData1 = &rsPlayInfo[i]`.  The reverse lookup is `(rsPLAYINFO*)lpsmSock->ExtData1`.

4. **Monster AI uses the same `smCHAR` type as players**: `chrAutoPlayer[AUTOPLAYER_MAX]` is an array of `smCHAR` objects.  Server-side monsters have `smCharInfo.State == smCHAR_STATE_ENEMY (1)` while player characters have `smCHAR_STATE_USER (0x80)`.

5. **Character save is heap-buffered**: `lpRecordDataBuff` points to a heap buffer allocated in `Server_AllocMemory()` (or from a large global `rsRecordDataBuff` block if `UseRecorMemory` is set, `OnSever.cpp:11083–11096`).  Saves go to both the buffer and a file.  `UseRecorMemory` is force-set to `TRUE` in `rsRefreshConfig()` (`OnSever.cpp:11439`).

6. **Party pointers are raw**: `lpPartyMaster` and `lpPartyPlayers[]` are raw `rsPLAYINFO*` pointers into the heap `rsPlayInfo[]` array.  These become dangling if a player disconnects without properly leaving the party.  `DisconnectPartyUser()` must be called before clearing `lpsmSock`.

7. **No automatic reconnection to DataServer from server side**: The DataServer connection is established once at startup.  If it drops, the GameServer simply stops forwarding cross-server packets until an admin restarts the process.

8. **`AutoDropItem.h` is a data file, not a function**: It is `#include`d into `OnSever.cpp` and declares static 3-D arrays of `DWORD` pairs for new-player weapon gifts keyed by character class and tier.

9. **`svrHaQuest.h` is a raw `switch` block**: It is `#include`d into the quest-handling function in `OnSever.cpp` without any wrapping function declaration.  This is the pattern used for large per-quest item-grant tables.

10. **`_W_DATA_SERVER` vs. `_W_SERVER`**: The DataServer must define **both** `_W_SERVER` and `_W_DATA_SERVER` to get `CONNECTMAX=4096`.  Defining only `_W_SERVER` gives `CONNECTMAX=1024` (GameServer).

11. **`UserPlayServer` and `LoginServer` are set lazily**: They are NOT set at startup from config or command line.  `UserPlayServer` becomes `TRUE` when the first `smTRANSCODE_TRANSPLAYDATA` packet arrives (`OnSever.cpp:21708`).  `LoginServer` becomes `TRUE` when the billing thread is first spawned.  A single binary can simultaneously become `LoginServer=1`, `AutoPlayServer=1`, and `UserPlayServer=1`.

12. **Billing uses `SQL.DLL` by default, direct ODBC as secondary**: The primary path (always compiled) calls function pointers loaded from `LoadLibrary("SQL")` in `DllServer.cpp`.  The direct ODBC path via `ACCOUNTDB` / `CLANDB` in `Gamesql.h` is only active with `#ifdef USE_NEW_SQLFUNCTIONS` (set in `NetType.h`).

13. **`srPlayMain()` is invoked by `WM_TIMER`, not a busy loop**: The 100ms timer (`SetTimer(hwnd, 0, 100, NULL)`) drives the server.  Inside `srPlayMain()`, the `FrameSkipTimer` loop runs up to 140 ticks to catch up on missed frames (at 70fps / 14ms per tick).

14. **`PlayerCount` is an approximation**: It is recounted by scanning `rsPlayInfo[].lpsmSock != 0` every 512 WM_TIMER cycles, not incremented/decremented atomically on connect/disconnect.  It includes system process connections.

15. **Korean source encoding**: All source files use EUC-KR encoding.  Standard grep/tools may garble or miss Korean comments.  Use `iconv -f EUC-KR -t UTF-8` or a Python `open(..., 'rb').read().decode('euc-kr')` pattern for reliable searching.

---

## Cross-References

- [../architecture/02-client-server-split.md](../architecture/02-client-server-split.md) — Describes how the same source compiles for both client and server.
- [../server/database-and-sql.md](../server/database-and-sql.md) — Detailed SQL schema and ODBC connection configuration.
- [protocol-packets.md](protocol-packets.md) — Full `smTRANSCODE_*` opcode table and packet struct layouts.
- [../systems/anticheat-and-security.md](../systems/anticheat-and-security.md) — Anti-cheat in depth.
