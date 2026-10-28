# Client/Server Code Split

## Purpose

The PTClassic source tree compiles **both** the game client (`game.exe`) and the dedicated game server (`ServerRelease.exe` / `DebugServer.exe`) from the **same set of `.cpp`/`.h` files**. The build target is selected entirely through preprocessor defines — principally `_W_SERVER` — set by the Visual C++ project configurations in `runmap3d.vcxproj`. There is no separate server-only source tree; server-specific logic lives in `src/Server/` and inside `#ifdef _W_SERVER` blocks scattered through shared files.

At runtime, the single `WinMain` entry point (`src/app/WinMain.cpp:353`) reads the appropriate `.ini` config file, then — only when the `_W_SERVER` binary is run — delegates to `ServerWinMain` in `src/server/OnSever.cpp:26761` if `smConfig.WinMode < 0`. Server initialization then happens unconditionally inside `SetupDefWindow()` (`src/server/OnSever.cpp:540`), which sets `ServerMode = TRUE` and calls `rsRefreshConfig()`, `InitGameSocket()`, `InitAll()`, and `InitBindSock()` in sequence.

---

## Key Files

| Path | Role |
|------|------|
| `src/app/config/NetType.h` | Central "feature flag" header — defines `_WINMODE_DEBUG`, `_DEBUG_SOCKET`, `USE_NEW_SQLFUNCTIONS`, `USE_NEW_FEATURES`, `_NEW_ITEM_FORMCODE_/2/3`, `_SERVER_MODE_OLD` (commented out). Included transitively by nearly every TU. |
| `src/Language/language.h` | Selects the locale via mutually-exclusive `_LANGUAGE_*` defines (`_LANGUAGE_KOREAN`, `_LANGUAGE_ENGLISH`, `_LANGUAGE_CHINESE`, etc.). Also defines anti-cheat feature flags (`_XTRAP_GUARD_4_SERVER`, `_XTRAP_GUARD_4_CLIENT` — currently commented out), packet XOR keys (`_PACKET_PASS_XOR`), and re-defines `_WINMODE_DEBUG` (line 113, currently active for English builds). |
| `src/network/transport/smwsock.h` | Derives `TCP_SERVPORT` (port number) and `CONNECTMAX` / `CONNECTMAX_MASK` from `_LANGUAGE_*` and `_W_SERVER`. |
| `src/network/protocol/smPacket.h` | Defines all network packet structures and opcodes (`smTRANSCODE_*`). Also declares `class rsPLAYINFO` (server-side per-connection state at line 1094), `struct rsSERVER_CONFIG` (at line 2434), `struct TRANS_SEVER_MAP` (at line 2409), `struct TRANS_CLIENT_FUNPOS` (at line 2673), and the `Serv_ConnectPlayer` / `Serv_DisconnectPlayer` callbacks (at lines 2651/2653). |
| `src/app/WinMain.cpp` | Single `WinMain` entry point. Routes to `ServerWinMain` when `_W_SERVER` and `smConfig.WinMode < 0` (lines 403–406). |
| `src/server/OnSever.cpp` | ~36 450-line file. Contains `ServerWinMain` (line 26761), `SetupDefWindow` (line 540, performs all startup), `Serv_ConnectPlayer` (line 26050), `Serv_DisconnectPlayer` (line 26135), `InitAll` (line 11035), `RemoveAll` (line 11177), `rsRefreshConfig` (line 1413), the main server packet dispatcher, all server-side game logic, and all functions gated on `#ifdef _W_SERVER`. |
| `src/server/onserver.h` | Server-only struct definitions: `STG_AREA` (line 130), `rsBLESS_CASTLE` (line 260), field/area constants, and extern declarations for `StageArea`, `rsPlayInfo` (line 237), `rsServerConfig` (line 235). |
| `src/Server/ClientFuncPos.cpp/.h` | Server-side anti-cheat: stores expected memory checksums of client functions by version; sends challenge packets; verifies replies. `CLIENT_FUNC_POS_MAX = 8` (line 39). |
| `src/Server/DllServer.cpp/.h` | External billing / SQL DLL interface (`bSql_*`, `bUrs_*` functions). Defines SQL log codes and the `LogITEM_QUE` (line 101) / `LogEVENT_QUE` (line 140) queues. |
| `src/Server/openlive.cpp/.h` | Handles the OpenLive billing server protocol (`smTRANSCODE_OPENLIVE = 0x38000000`). Receives billing updates, updates `rsPlayInfo` time/GP fields, and supports admin IP override. The `PACKET` struct is defined in `openlive.h`. |
| `src/Server/gameSQL.cpp/.h` | SQL database class implementations (`ACCOUNTDB`, `CLANDB`, `SQLDATA_BASE`); entire file body is inside `#ifdef _W_SERVER` (line 12). |
| `src/server/PartySever.cpp` | Server-side party management logic. |
| `src/Server/Svr_Damge.cpp/.h` | Server-authoritative damage computation. |
| `src/Server/svrEventSpawn.cpp/.h` | Server-side event monster spawning system. |
| `src/AreaServer.cpp/.h` | **Client-side** area-server connection manager. Maintains connections to up to two game-server instances for dual-field display; runs as a background thread. `AreaServerMode` global defined at line 23. |
| `src/network/dispatch/netplay.cpp` | Shared network packet dispatch (~12 850 lines). Uses `if (ServerMode)` / `if (AreaServerMode)` runtime branches where behavior differs, rather than compile-time `#ifdef`. |
| `src/game/actors/character.cpp` | Shared character simulation (~15 900 lines). Uses `if (!ServerMode)` to skip client rendering paths. |
| `src/app/config/fileread.cpp` | Config/data file parser. WinMode parsing is at lines 2864–2885; `_W_SERVER` guard around "SERVER" keyword at lines 2869–2874. |
| `runmap3d.vcxproj` | VS project file. Defines the six build configurations and sets `_W_SERVER` for the two server configs (lines 224 and 274). |

---

## Build Configurations

`runmap3d.vcxproj` defines six configurations for the single project:

| Configuration | `_W_SERVER` | `_DEBUG` | `TargetName` | Output Dir | Purpose |
|---|---|---|---|---|---|
| `ClientRelease\|Win32` | **no** | no | `game` → `game.exe` | `bin/Client/` | Production client |
| `DebugClient\|Win32` | **no** | yes | `$(Configuration)Client` → `DebugClient.exe` | `bin/Client/` | Debug client |
| `Debug\|Win32` | **no** | yes | `$(Configuration)Client` → `DebugClient.exe` | `bin/Client/` | Alias / legacy |
| `Release\|Win32` | **no** | no | (default `runmap3d`) | `Release/` | Legacy release |
| `DebugServer\|Win32` | **yes** | yes | `$(Configuration)` → `DebugServer.exe` | `bin/Server/` | Debug server |
| `ServerRelease\|Win32` | **yes** | no | `$(Configuration)` → `ServerRelease.exe` | `bin/Server/` | Production server |

Key lines from the vcxproj:
```
DebugServer:   PreprocessorDefinitions = WIN32;_DEBUG;_WINDOWS;_CRT_SECURE_NO_WARNINGS;_W_SERVER  (line 224)
ServerRelease: PreprocessorDefinitions = WIN32;_WINDOWS;_CRT_SECURE_NO_WARNINGS;_W_SERVER         (line 274)
```

No `_W_SERVER` in the client configs — that is the **sole compile-time gate** between server and client code paths.

---

## Controlling Preprocessor Defines

### `_W_SERVER` (the master gate)

Defined **only** by the DebugServer and ServerRelease build configurations in `runmap3d.vcxproj`. Not defined anywhere in source headers. Everything guarded by `#ifdef _W_SERVER` is server-only.

Notable effects:

- `src/app/WinMain.cpp:344–347` — includes `mini_dump.h` and instantiates `Mini_Dump CMiniDump` for crash handling in server builds only.
- `src/server/OnSever.cpp:53` — when `_W_SERVER` is defined, includes `ServerMsg.h` (server locale chat strings); otherwise, all string pointers are defined as empty stubs, meaning the same TU compiles into the client build as a no-op placeholder.
- `src/server/OnSever.cpp:483–489` — selects admin IP range string constants based on build type.
- `src/server/OnSever.cpp:1416–1472` — `rsRefreshConfig()` body is entirely gated; the client version is a no-op that returns `TRUE` immediately.
- `src/server/ClientFuncPos.cpp:191–210` — the bytecode blob `BCode_funcCheckMemSum[]` (used for anti-cheat challenges) is only compiled when `_W_SERVER`; client gets a two-byte zeroed array.
- `src/server/gameSQL.cpp:12` — the entire SQL implementation is inside `#ifdef _W_SERVER`.
- `src/server/OnSever.cpp:11099–11104` — `InitAll()` initializes `sqlAccountDb` and `sqlClanDb` only when both `_W_SERVER` and `USE_NEW_SQLFUNCTIONS` are defined.
- `src/network/transport/smwsock.h:68–84` — `CONNECTMAX` is set to **1024** (server) vs **64** (client); if `_W_DATA_SERVER` were also defined (not set anywhere in this source tree), it would rise to **4096**. `_W_DATA_SERVER` is referenced only in `smwsock.h`; no project config or source header currently defines it.
- `src/app/config/fileread.cpp:2869–2874` — the "SERVER" keyword branch in WinMode parsing only exists when `_W_SERVER` is defined, so a client binary ignores `WinMode = SERVER` even if placed in a config file.

### `_WINMODE_DEBUG`

Defined in **two** places in the current build:
- `src/app/config/NetType.h:14` — always active (unconditional `#define`).
- `src/Language/language.h:113` — also active for English builds (comment says "풀어주고 만든다" = "open when building for GM/server").

When enabled, `fileread.cpp:2877–2884` allows the `hotuk.ini` config to set `WinMode = WINDOW` (windowed mode, `smConfig.WinMode = 1`). Without it, `WinMode` is always forced to 0 (fullscreen). Note: `_LANGUAGE_WINDOW` is a distinct auto-defined symbol (in `language.h`) used for checking windowed-mode support; it is derived from `_LANGUAGE_ENGLISH`/`_LANGUAGE_VEITNAM`/`_LANGUAGE_CHINESE`, not from `_WINMODE_DEBUG`.

### `_DEBUG_SOCKET` (defined in `src/app/config/NetType.h:17`, under `_WINMODE_DEBUG`)

Controls socket diagnostic output in `src/network/transport/smwsock.cpp`. When set, the socket layer `#include`s `smlib3d/smd3d.h` and can call `AddChatBuff` to show network errors in the chat buffer. Note: `smwsock.cpp` also unconditionally `#define`s `_DEBUG_SOCKET` at line 100 (overriding the header for that TU regardless), making `NetType.h`'s define redundant for that specific file.

### `_SERVER_MODE_OLD` (disabled in `src/app/config/NetType.h:12`)

Commented out. Toggles between old and new item-drop validation. When **defined**, the server skips `CheckItemForm()` when a client drops an item (`src/server/OnSever.cpp:23095–23127`). When **not defined** (current default), the server validates item form codes before placing the item on the ground. Also affects record data decoding in `src/persistence/characters/record.cpp:2696`.

### `_USE_DYNAMIC_ENCODE` (disabled in `src/app/config/NetType.h:21`)

Not currently active. Comment says "dont work yet." Gated sections appear in `src/game/combat/Damage.cpp`, `src/network/dispatch/netplay.cpp`, `src/game/skills/SkillSub.cpp`, and `src/server/OnSever.cpp` / `src/server/Svr_Damge.cpp`. Intended to enable the original dynamic XOR encoding of damage packets; currently the simpler static encode is used.

### `USE_NEW_SQLFUNCTIONS` (defined in `src/app/config/NetType.h:23`)

When active, `src/server/OnSever.cpp:11100–11103` (inside `InitAll()`) initializes `sqlAccountDb` and `sqlClanDb` (the new ODBC-based classes in `gameSQL.cpp`). `src/server/DllServer.cpp:2287` also switches to a new SQL path for clan tickets. Without it, the older DLL-based billing interface (`bSql_*` functions) is used exclusively.

### `USE_NEW_FEATURES` (defined in `src/app/config/NetType.h:24`)

A general feature gate checked in several UI/gameplay files: `src/presentation/ui/login/HoOpening.cpp:161`, `src/game/actors/sinCharStatus.cpp:494`, `src/game/items/HaPremiumItem.cpp:1663`, `src/game/items/sinShop.cpp:1514–1522`, `src/server/OnSever.cpp:18414`, etc. Enables various newer game mechanics (exact scope varies per callsite — see each file).

### `_NEW_ITEM_FORMCODE_` / `_NEW_ITEM_FORMCODE2` / `_NEW_ITEM_FORMCODE3`

All defined in `src/app/config/NetType.h` (lines 5, 8, 10). Control which item authentication checksum algorithm is active. Details in `src/game/items/ItemForm.h` and `src/game/items/ItemForm2.h`. `_NEW_ITEM_FORMCODE_` is the baseline; `_NEW_ITEM_FORMCODE2` was added for Chinese/English servers; `_NEW_ITEM_FORMCODE3` for Thai/Japanese. When neither `_NEW_ITEM_FORMCODE_` nor `_NEW_ITEM_FORMCODE2` is defined, older form-code validation is used (`src/server/OnSever.cpp:15611`, `27915`).

### `_BELLATRA_OLD_VERSION` and `_BELLATRA_OLD_VERSION_NOMOEY` (both disabled in `src/server/OnSever.cpp:50–51`)

Both are commented out (`//#define`). They control the **SoD (Sector of Doom, a.k.a. "하드코어" hardcore event)** game mode:

- `_BELLATRA_OLD_VERSION` (lines 4308 and 4316) — controls the `rsSOD_ScoreDiv` value, which is the divisor applied to SoD event scores when computing experience points awarded. When defined: English = 35, other = 18. When not defined (current): English = 30, other = 15. A smaller divisor means higher per-point XP awards.
- `_BELLATRA_OLD_VERSION_NOMOEY` (line 4954, note typo "NOMOEY" for "NOMONEY") — when defined, sets prize money to 0 for SoD event losers. When not defined (current), losers receive `score - (score * rsSOD_Tax / 100)` Perin (after the server-side tax rate, default 5%).

### `_LANGUAGE_*` defines (in `src/Language/language.h`)

Exactly one locale macro is defined at a time. Current default (as committed): `_LANGUAGE_ENGLISH` is active (line 13). These determine:

- `TCP_SERVPORT` — the listen port:
  - Korean = 10003 (10009 when `_TEST_SERVER`)
  - Chinese = 10004
  - Taiwan = 10005
  - Japanese = 10006
  - Thai = 10008
  - English (non-Philippine) = 10009
  - Philippine = 10010
  - Vietnam = 10011
  - Brazil = 10012
  - Argentina = 10014
- `_PACKET_PASS_XOR` — the XOR byte for packet encoding/decoding. Defined per-locale in `language.h` (lines 124–146):
  - Chinese = `0xAE` (line 125)
  - Taiwan = `0xCA` (line 129)
  - English = `0xED` (line 133)
  - Brazil = `0x6E` (line 137)
  - Argentina = `0x7A` (line 141)
  - Thai = `0x6A` (line 145)
  - Korean, Japanese, Vietnam, Philippines (inherits English): **not defined** — for these locales `_PACKET_PASS_XOR` has no `#define`, so `smwsock.cpp:1218` sets `bEncXor = 0` and `bDecXor = 0` (no XOR obfuscation applied).
- Locale-specific message strings in `src/server/OnSever.cpp`.
- Minor gameplay rules: `AccountPerl = 40` for non-Korean, `= 100` for Korean (`src/server/OnSever.cpp:617–619`).
- Feature availability: `_LANGUAGE_ENGLISH` also enables `_ON_MAP`, `_ON_PET`, `_ON_PRIVATE_SHOP`, `_QUEST_CHAOS_WING`, `_CUSTOM_FONT` (language.h lines 202–208).

### Anti-cheat feature flags

| Define | Source File | Purpose |
|--------|------------|---------|
| `_npGAME_GUARD_AUTH` | `src/network/protocol/smPacket.h:9` (used), no active `#define` found — must be set per-project | nProtect GameGuard server-side auth; `rsRefreshConfig` loads `CSAuth.tab/.idx` when set. |
| `_XTRAP_GUARD_4_SERVER` | `src/Language/language.h:157` (commented out) | XTrap D5 server DLL; `ServerWinMain` calls `XTrap_S_LoadDll()` when set. |
| `_XTRAP_GUARD_4_CLIENT` | `src/Language/language.h:155` (commented out) | XTrap D5 client DLL. |
| `_XIGNCODE_SERVER` | `src/Language/language.h:119` (**currently active**) | XignCode server SDK; `InitAll` calls `ZSWAVE_Initialize`, `ServerWinMain` calls `ZSWAVE_Uninitialize`. |
| `_XIGNCODE_CLIENT` | `src/Language/language.h:116` (commented out) | XignCode client SDK. |
| `_CHECK_MESH` | `src/Language/language.h:102` (commented out) | Server-side model file integrity check (see `OnSever.cpp:1183`). |
| `_TEST_SERVER` | `src/Language/language.h:122` (commented out) | Switches Korean server port from 10003 to 10009. Also gates special test-server gameplay features. |
| `_xTrap_GUARD` | `src/network/protocol/smPacket.h:1028` (used), no active `#define` found | Older XTrap SDK. |

Note: `_npGAME_GUARD_AUTH` and `_xTrap_GUARD` appear to be activated via command-line preprocessor flags in older build configurations that are not present in the current `runmap3d.vcxproj`.

---

## Key Classes and Structures

### `class rsPLAYINFO` (`src/network/protocol/smPacket.h:1094`)

Server-side per-connection state object. One instance per connected TCP socket. The global array is `extern rsPLAYINFO *rsPlayInfo` (declared in `src/server/onserver.h:237`; the pointer is allocated at server startup). Key fields:

| Field | Type | Meaning |
|-------|------|---------|
| `szServerID[32]` | `char[]` | Server ID (for multi-server setups) |
| `szID[32]` | `char[]` | User account ID |
| `szName[32]` | `char[]` | Character name |
| `dwCode_ID` | `DWORD` | Hash of `szID` for fast lookup (`GetSpeedSum`) |
| `dwCode_Name` | `DWORD` | Hash of `szName` |
| `AdminOperMode` | `int` | Admin operation mode index |
| `lpsmSock` | `smWINSOCK*` | Owning socket |
| `smCharInfo` | `smCHAR_INFO` | Full character data |
| `lpRecordBase` | `rsRECORD_DBASE*` | In-memory save data |
| `AdminMode` | `int` | Non-zero if GM account |
| `AdminIP` | `int` | Logged in from an admin IP address |
| `dwObjectSerial` | `DWORD` | Unique runtime object serial |
| `Client_Version` | `int` | Client version reported at login (`smPacket.h:1288`) |
| `dwClientFuncChk_1/2` | `DWORD` | Outstanding anti-cheat challenge addresses |
| `FuncChkFailCount1/2` | `int` | Failure counters for anti-cheat checks |
| `FuncChkSucessCount1/2` | `int` | Success counters for anti-cheat checks |
| `dwFuncChkErrorFlag` | `DWORD` | Non-zero disables item handling for this connection |
| `srPlayBuff[srPLAYBUFF_MAX+1][TRANS_BUFF_SIZE]` | `char[][]` | Pending outbound data queue |
| `ThrowItemInfo[THROW_ITEM_INFO_MAX]` | `sTHROW_ITEM_INFO[]` | Items on ground from this player |
| `InvenItemInfo[INVEN_ITEM_INFO_MAX+16]` | `sTHROW_ITEM_INFO[]` | Server-side inventory mirror |
| `WareHouseItemInfo[120]` | `sTHROW_ITEM_INFO[]` | Warehouse mirror |
| `dwDecPacketCode` | `DWORD` | Packet XOR key |
| `bPacketXor[2]` | `BYTE[]` | Packet XOR decode bytes |
| `lpAreaPlayInfo` | `rsPLAYINFO**` | Cross-area player link (when transferring between areas) |
| `dwSendFrames[CONNECTMAX]` | `DWORD[]` | Per-other-player data send frame counters (`smPacket.h:1242`) — size varies by build |
| `szGPCode[16]` | `char[]` | Billing GP code from OpenLive |
| `DisuseDay` | `time_t` | Billing expiry day |
| `UsePeriod` | `int` | Billing use period in seconds |
| `GpCode` | `int` | Decoded GP code |
| `Bl_RNo` | `int` | PC-bang record number |
| `EventMode` | `int` | Event mode flag |
| `EventScore` | `int` | SoD event score |
| `lpPartyMaster` | `rsPLAYINFO*` | Party leader pointer |
| `lpPartyPlayers[PARTY_PLAYER_MAX]` | `rsPLAYINFO*[]` | Party member pointers |
| `dwClanCode` | `DWORD` | Player's clan code |

**Critical gotcha**: `dwSendFrames[CONNECTMAX]` is an in-struct array whose size depends on the build's `CONNECTMAX` (64 / 1024 / 4096). Do not serialize `rsPLAYINFO` across builds or across network boundaries.

### `struct rsSERVER_CONFIG` (`src/network/protocol/smPacket.h:2434`)

Loaded from `hotuk_server.ini` via `smConfigDecode`. Declared extern in `src/server/onserver.h:235`. Notable fields:

| Field | Type | Meaning |
|-------|------|---------|
| `szServerName[64]` | `char[]` | Server display name |
| `LimitVersion` | `int` | Minimum acceptable client version |
| `LimitVersionMax` | `int` | Maximum accepted client version |
| `ConnectUserMax` | `DWORD` | Cap on simultaneous connections (applied at `OnSever.cpp:1443`) |
| `TestSeverMode` | `int` | Enables debug-server mode when `== (LimitVersion+1)*88` (`rsRefreshConfig:1458`) |
| `ClientFuncCheckMode` | `int` | Anti-cheat memory check mode selector |
| `ServerInventoryMode` | `int` | Enables server-authoritative inventory (forced to TRUE in `rsRefreshConfig:1438`) |
| `UseRecorMemory` | `int` | Record data memory-buffer mode (forced to TRUE in `rsRefreshConfig:1439`) |
| `PotionMonitor` | `int` | Potion monitoring (forced to TRUE in `rsRefreshConfig:1440`) |
| `BlessCastleMode` | `int` | Enable Bless Castle siege |
| `Event_*` | `int` | Event flags (one per event type; >20 distinct event types) |
| `szAdminPassword[3][32]` | `char[][]` | GM passwords |
| `AdminIP[ADMIN_IP_MAX][2]` | `DWORD[][]` | Admin IP ranges (ADMIN_IP_MAX = 16) |
| `AdminIP_Count` | `int` | Count of admin IP ranges |
| `DebugID_Count` / `szDebugID[32][32]` | `int`/`char[][]` | Accounts allowed to bypass checks |
| `AreaServer` | `TRANS_SEVER_MAP` | Embedded server map for area routing |
| `Disable_LogIn` | `int` | Disables all new logins |
| `TT_DataServer[TT_DATA_SERVER_MAX]` | `TT_DATA_SERVER_INFO[]` | Data server connection info (max 16) |

### `class STG_AREA` (`src/server/onserver.h:130`)

Server-side zone/field instance. Up to `STAGE_AREA_MAX = 64` (defined at `onserver.h:230`) instances in the `StageArea[]` global array. Key fields:

| Field | Type | Meaning |
|-------|------|---------|
| `lpStage` | `smSTAGE3D*` | 3D map mesh (geometry used for collision) |
| `lpField` | `sFIELD*` | Field descriptor |
| `StartPoint[STG_START_POINT_MAX]` | `STG_START_POINT[]` | Respawn point list (max 200) |
| `StgItems[STG_ITEM_MAX]` | `STG_ITEMS[]` | Items currently on the ground (max 1024) |
| `lpCharMonster[STG_MONSTER_MAX]` | `smCHAR*[]` | Spawned monster pointers (max 256) |
| `rsMonsterList` | `rsSTG_MONSTER_LIST` | Monster spawn config table |
| `FieldNightDay` | `DWORD` | Day/night cycle timer |
| `dwActiveMode` | `DWORD` | Which spawn tables are active (spp/spc flags) |

Key methods:
- `STG_AREA::Main()` — called every server tick; drives monster AI, item timers, event spawns.
- `STG_AREA::OpenMonster(lpStgCharInfo, gGroup)` — instantiates a new `smCHAR` monster.
- `STG_AREA::AddItem(psITEM*, x, y, z)` — places an item on the ground; returns `STG_ITEMS*`.
- `STG_AREA::SendStgItemToNearUsers(lpStgItem)` — broadcasts item placement to nearby connected players.
- `STG_AREA::SetStartPosChar(lpChar)` — finds a respawn point for a player.

### `struct TRANS_SEVER_MAP` (`src/network/protocol/smPacket.h:2409`)

Packet from the server to the client listing IP addresses of all game servers, indexed by field code. `SERVER_MAP_MAX = 64` (defined at `smPacket.h:2407`).

```cpp
struct TRANS_SEVER_MAP {
    int  size, code;
    DWORD dwTemp[30];
    int   IP_Count;
    DWORD dwIP[SERVER_MAP_MAX];  // indexed by field code
};
```

Received by the client via `RecvAreaServerMap` (`src/network/transport/AreaServer.cpp:301`), which copies the map to `TransAreaServer` (global at `AreaServer.cpp:22`), sets `AreaServerMode = TRUE` (line 306), and spawns the `AreaServer_ControlThread` if not already running (line 310).

### `struct TRANS_CLIENT_FUNPOS` (`src/network/protocol/smPacket.h:2673`)

Anti-cheat packet sent from server to client; the client is expected to reply with a memory checksum. `dwFUNC_VALUE_MAX = 64` (smPacket.h:2665).

```cpp
struct sFUNC_VALUE {
    DWORD dwFunc;    // base address of function in client memory
    DWORD dwLen;     // length to checksum
    DWORD dwChkSum;  // expected checksum
};

struct TRANS_CLIENT_FUNPOS {
    int  size, code;
    int  ClientVersion;
    DWORD dwFunc_CheckMemSum;
    int   FuncCount;
    sFUNC_VALUE dwFuncValue[dwFUNC_VALUE_MAX];  // max 64 entries
};
```

Server stores up to `CLIENT_FUNC_POS_MAX = 8` of these (one per client version) in `ClientFuncPos[]` (`src/server/ClientFuncPos.cpp:41`).

### `struct rsBLESS_CASTLE` (`src/server/onserver.h:260`)

Server state for Bless Castle siege events. Notable fields: `CastleMode`, `dwMasterClan`, `dwBattleOverTime`, `Tax`, `BlessCastleSetup`. Extern declared at `src/server/onserver.h:293` (`extern rsBLESS_CASTLE rsBlessCastle;`).

### OpenLive packet structures (`src/server/openlive.h`)

```cpp
typedef struct _gamedate {
    char UserID[30];     // account ID
    char GPCode[16];     // GP code string
    char DisuseDay[30];  // expiry date string
    char UsePeriod[30];  // use period string
    char Guid[50];       // GUID
    char PCRno[14];      // PC-bang record number
} gamedate;

typedef struct _PACKET {
    int size;
    int code;            // always smTRANSCODE_OPENLIVE = 0x38000000
    int OpenLiveCode;    // billing sub-command (1, 2, 100428, 100418, 100438)
    gamedate jungdata;
} PACKET;

typedef struct _RPACKET {
    int size;
    int code;            // 0 = fail, 1 = success
    char UserID[30];
} RPACKET;
```

---

## Runtime Mode Selection

The `WinMain` in `src/app/WinMain.cpp` dispatches between client and server **at runtime** based on the `WinMode` key in the INI file:

```cpp
// src/app/WinMain.cpp:387-406:
#ifdef _W_SERVER
    smConfigDecode("hotuk_server.ini");
#else
    smConfigDecode("hotuk.ini");
#endif
// ...
#ifdef _W_SERVER
    if (smConfig.WinMode < 0)
        return ServerWinMain(hInst, hPreInst, lpCmdLine, nCmdShow);
#endif
// ... client path continues ...
```

`WinMode` values:
- `-1` — server mode (set when `hotuk_server.ini` contains `*WinMode = SERVER`, i.e. the Korean string "서버모드")
- `0` — fullscreen client
- `1` — windowed client (only when `_WINMODE_DEBUG` is active)

The INI parser in `src/app/config/fileread.cpp:2864–2885` accepts "FULLSCREEN" → 0, "WINDOW" → 1 (only under `_WINMODE_DEBUG`), and "SERVER" → -1 (only under `_W_SERVER`), or their Korean equivalents ("전체화면"/"창모드"/"서버모드"). The "SERVER" keyword branch is itself gated on `#ifdef _W_SERVER` (`fileread.cpp:2869–2874`).

Once `ServerWinMain` is called, it immediately calls `SetupDefWindow()` (`src/server/OnSever.cpp:26787`). It is inside `SetupDefWindow` — not a menu handler — that `ServerMode = TRUE` is set and the entire server initialization runs:

```
ServerWinMain (OnSever.cpp:26761)
  |
  [optional: XTrap/XignCode DLL init]
  |
  SetupDefWindow()                    -- OnSever.cpp:540
      |
      RegisterClass + CreateWindow    -- create 320x240 server window
      LoadMenu (IDR_MENU1/2)
      TrayIconCreat()
      ServerMode = TRUE               -- OnSever.cpp:624
      rsRefreshConfig()               -- OnSever.cpp:628 (reads hotuk_server.ini, initializes admin, etc.)
      InitGameSocket(TRUE)            -- OnSever.cpp:632
      InitAll()                       -- OnSever.cpp:634
      InitBindSock(port)              -- OnSever.cpp:637-639
  |
  PeekMessage loop (WaitMessage / PM_REMOVE)
  |
  [WM_QUIT / Quit flag set]
      rsSaveCastleInfo()
      bSql_ServerExit()
      TrayIconClose()
      CloseBindSock()
      RemoveAll()
      [optional: XignCode uninit]
```

**Important**: The `WM_COMMAND / ID_START` case in `WndProc` (line 26650) is a stub — it does nothing and immediately `break`s. The server starts automatically when the window is created, not when a user clicks a menu item.

`ServerMode` global is declared in `src/server/OnSever.cpp:520` and declared `extern int ServerMode` in `src/network/protocol/smPacket.h:2647`. This is the **runtime gate** used in shared files (instead of `#ifdef`) to choose server vs client code paths.

---

## `rsRefreshConfig()` Detail (`src/server/OnSever.cpp:1413`)

Called once during startup from `SetupDefWindow()`, and again when the user selects `ID_CONFIG` from the server menu (line 26668). Body is gated on `#ifdef _W_SERVER`. It:

1. Acquires `cSerSection` critical section.
2. Re-reads `hotuk_server.ini` via `smConfigDecode`.
3. Calls `InitAdminCommand()` to reset admin commands.
4. Applies `rsServerConfig.LimitVersion` → `Server_LimitVersion`.
5. Copies `rsServerConfig.szServerName` → `TransServerList.szServerName`.
6. Forces `ServerInventoryMode`, `UseRecorMemory`, `PotionMonitor` all to TRUE (lines 1438–1440).
7. Calls `rsResetBackList()` (bad-player list reset).
8. Calls `rsResetClientFuncPos()` (anti-cheat state reset).
9. Calls `InitCrackFinding()`.
10. Releases critical section.
11. Checks if `TestSeverMode == (LimitVersion+1)*88` → sets `DebugServerMode=TRUE`.
12. Calls `rsInit_SerToServer()` (inter-server connection setup).
13. Under `_npGAME_GUARD_AUTH`: loads `CSAuth.tab/.idx`.
14. Under `_XTRAP_GUARD_4_SERVER`: calls `rsXTrap_Init()`.

---

## `InitAll()` Detail (`src/server/OnSever.cpp:11035`)

Called once during startup. Loads all game data and allocates runtime structures:

1. Optional `ZSWAVE_Initialize()` under `_XIGNCODE_SERVER`.
2. Checks computer name against `szDebugServer`; sets `DebugServerMode` if matched.
3. Computes `ServerNameCode = GetSpeedSum(szServerName)`.
4. Initializes notice message buffer.
5. `Server_AllocMemory()` — allocates `rsPlayInfo` array and related server memory.
6. Optionally allocates `rsRecordDataBuff` block (`UseRecorMemory` flag — forced TRUE by `rsRefreshConfig`).
7. Zeros all `rsPlayInfo[0..CONNECTMAX-1]` slots; links each to its `lpRecordDataBuff` slice.
8. Under `_W_SERVER + USE_NEW_SQLFUNCTIONS`: initializes `sqlAccountDb` and `sqlClanDb` (line 11101–11102).
9. `InitMaterial()` — material table initialization.
10. `srInitChar()` — character tables.
11. `InitMonster()` — monster group tables.
12. `InitItems()` — item tables.
13. `LoadOftenNpc()` — pre-loads frequently-used NPC data.
14. `InitCrackFinding()` — crack-detection setup.
15. `Stage_StepHeight = fONE*20` — step height for monsters.
16. `StageArea = new STG_AREA[STAGE_AREA_MAX]` + `srReadStage()` — allocates and populates all area instances from stage files.
17. `ConvertMonsterNames()` — locale-specific monster name mapping.
18. Sets `AutoPlayServer = rsServerConfig.AutoPlayer`.
19. `SetTimer(hwnd, 0, 100, NULL)` — starts the 100ms server tick timer.
20. `InitLogSql()` — SQL logging init.
21. `rsResetClientFuncPos()` — anti-cheat function position reset.
22. `rsLoadCopiedItemList()` — loads list of known-copied items.
23. `RecordShutdownLog(50020, ...)` — logs server start event to DB.
24. `rsInit_SerToServer()` — inter-server connection setup.
25. `rsInit_Castle()` — Bless Castle siege state init.

---

## Data Flow: Connection Lifecycle (Server Side)

```
TCP accept (smwsock layer)
    |
    v
ConnectPlayer(lpsmSock)          [src/network/dispatch/netplay.cpp:5723]
    |
    +-- if (ServerMode) --> Serv_ConnectPlayer(lpsmSock)
                                [src/server/OnSever.cpp:26050]
                                Increments PlayerCount
                                Allocates/links rsPLAYINFO slot, links socket

Packet receive loop (per socket)
    |
    v
RecvPacket (smwsock layer) --> game packet dispatch
    |
    +-- Server path: large switch on packet code
        [src/server/OnSever.cpp: main packet dispatch ~line 11500+]
        Cases: smTRANSCODE_RECORDDATA (login/char load),
               smTRANSCODE_POSITION (movement),
               smTRANSCODE_ATTACKDATA (combat),
               smTRANSCODE_THROWITEM (drop item),
               smTRANSCODE_COMMAND_* (skill use, NPC interaction),
               smTRANSCODE_OPENLIVE (billing server protocol, line 25533),
               ... hundreds of cases ...

TCP close
    |
    v
DisconnectPlayer(lpsmSock)       [src/network/dispatch/netplay.cpp:5761]
    |
    +-- if (ServerMode) --> Serv_DisconnectPlayer(lpsmSock)
                                [src/server/OnSever.cpp:26135]
                                Saves character data
                                Removes from rsPlayInfo[]
                                Broadcasts departure to nearby players
```

---

## Data Flow: Area Server (Client Side)

The client can be connected to **two** game server instances simultaneously (for dual-area rendering at field boundaries). The logic lives entirely in `src/network/transport/AreaServer.cpp`:

1. Server sends `TRANS_SEVER_MAP` packet → `RecvAreaServerMap()` (`AreaServer.cpp:301`) copies the map to `TransAreaServer`, sets `AreaServerMode = TRUE` (line 306), and spawns `AreaServer_ControlThread` if not already running (line 310).
2. The control thread (defined at `AreaServer.cpp:65`, period: 1 second) inspects `StageField[0/1]` to find which two field codes the player is adjacent to, maps them to IPs via `TransAreaServer.dwIP[FieldCode]`.
3. If a required IP is not already in `lpWSockServer_Area[0/1]`, it calls `smConnectSock3(ip, TCP_SERVPORT)` to open a new connection.
4. Stale connections (to IPs no longer needed) are closed with `lpWSockServer_Area[i]->CloseSocket()`.
5. The display-facing pointers `lpWSockServer_DispArea[0/1]` are updated to the current live sockets.
6. When the client first connects to an area server, `AreaSetObjectSerial()` (`AreaServer.cpp:36`) is called to send the player's `smCHAR_INFO` and object serial to the new area server.

The `AreaServerMode` flag (global in `src/network/transport/AreaServer.cpp:23`, set to `TRUE` at line 306) is checked in many places in `src/network/dispatch/netplay.cpp` and `src/app/playmain.cpp` to route certain packets through the area-server connection instead of (or in addition to) the main connection.

---

## OpenLive Billing Protocol (`src/server/openlive.cpp`)

The billing server is a separate process that connects to the game server and sends `PACKET` structures with `code = smTRANSCODE_OPENLIVE = 0x38000000` (dispatched at `OnSever.cpp:25533`).

`RecvOpenLivePacket` (`openlive.cpp:28`) switches on `lpPacket->OpenLiveCode`:

| `OpenLiveCode` | Action |
|----------------|--------|
| `1` | Looks up `rsPLAYINFO` by `UserID` (using `GetSpeedSum` hash then `lstrcmpi`). Writes `GpCode`, `szGuid`, `DisuseDay`, `UsePeriod`, `GpType`, `Bl_RNo`, `dwPeriodTime` into the slot. Calls `bSql_GetGPCode` to resolve the GP code. Calls `srDisplayBillingTime`. Replies with `RPACKET {code=1, UserID=...}`. |
| `2` | Calls `bSql_ChangeUserIdGpCodeGame(PCRno)` — dequeues a pending "change account" request (billing account change flow). Replies with `RPACKET {code=1}`. |
| `100428` | Admin: requires magic `UserID == "720417"`. Sets `rsServerConfig.AdminIP[0] = 0xFFFFFFFF` (allow all IPs as admin). |
| `100418` | Admin: requires magic `UserID == "720417"`. Adds an IP range to `rsServerConfig.AdminIP` using `DisuseDay` as IP start and `UsePeriod` as IP end (both passed through `GetSwapIPCode`). |
| `100438` | Admin: requires magic `UserID == "720417"`. If `lpsmSock->szIPAddr == lpPacket->jungdata.DisuseDay` (calling IP matches), triggers `rsShutDown()` — initiates server shutdown. |

**Authentication flow**: The "OpenLive code 2" path simply calls `bSql_ChangeUserIdGpCodeGame(PCRno)` and replies success. There is no further handshake — the billing server is trusted by IP. Admin operations (codes 100428, 100418, 100438) all require the magic user ID `720417`; this acts as a shared secret. The full billing authentication flow (initial connection, credential exchange) is handled by the billing server software itself, not documented in this source tree.

---

## ClientFuncPos Anti-Cheat (`src/server/ClientFuncPos.cpp`)

A memory-checksum challenge system that detects modified client binaries:

1. **Registration** (`rsRecvClientFuncPos`, `ClientFuncPos.cpp:~50`): When the server receives `smTRANSCODE_CLIENT_FUNCPOS`, it saves the `TRANS_CLIENT_FUNPOS` to `FuncBox/<version>.dat` and adds it to the in-memory `ClientFuncPos[CLIENT_FUNC_POS_MAX]` table.

2. **Challenge** (`rsSendFuncMemToClient`, `ClientFuncPos.cpp:213`): Called periodically per player. Sends two things to the client:
   - The `BCode_funcCheckMemSum[]` bytecode blob (an x86 checksum routine, compiled only for `_W_SERVER` builds at lines 191–210; client receives a zeroed 2-byte stub).
   - A `TRANS_FUNC_MEMORY` packet containing target function address and length to checksum.
   - Records the outstanding challenge in `lpPlayInfo->dwClientFuncChk_1` (or `_2`).

3. **Verification** (`rsCompClientFuncMem`): When the client replies with `smTRANSCODE_FUNCTION_MEM` / `smTRANSCODE_FUNCTION_MEM2`, the server checks the returned checksum against the expected value. Failure increments `FuncChkFailCount1`; on mismatch with a non-admin player, `dwFuncChkErrorFlag` is set and `smTRANSCODE_FUNCERROR` is sent to the client, blocking further item operations.

---

## Non-Obvious Conventions and Gotchas

1. **`#ifdef _W_SERVER` inside `src/server/OnSever.cpp` is not the only gate.** Many server-only functions are also only called from the server's packet dispatch (which is itself in `OnSever.cpp`), so they are effectively unreachable in the client binary even without an `#ifdef`.

2. **`ServerMode` global is the runtime analog to `_W_SERVER`.** Shared files (`netplay.cpp`, `playsub.cpp`, `character.cpp`) use `if (ServerMode)` runtime checks rather than compile-time `#ifdef`. This is intentional: the shared code must compile into both binaries, and some functions (e.g., `ConnectPlayer`, `DisconnectPlayer`) are called from socket callbacks.

3. **`AreaServerMode` is a second runtime flag** (`src/network/transport/AreaServer.cpp:23`) separate from `ServerMode`. It is set to `TRUE` in the **client** when the server sends a `TRANS_SEVER_MAP` packet, enabling multi-area connections. `ServerMode` and `AreaServerMode` are never both `TRUE` simultaneously.

4. **`smConfig.WinMode = -1` is the actual server trigger**, not `_W_SERVER` alone. If a `_W_SERVER` binary is run with a `hotuk_server.ini` that does not set `WinMode = SERVER`, it falls through to the client rendering path and attempts to start as a (broken) client.

5. **`src/server/OnSever.cpp` is compiled into both client and server builds.** The entire 36 450-line file is in `runmap3d.vcxproj` without any configuration exclusion. Code not inside `#ifdef _W_SERVER` is compiled for both. This includes `rsPlayInfo`, `STG_AREA`, `ServerWinMain` as dead code in the client binary.

6. **The server starts immediately on window creation.** `SetupDefWindow()` is called directly by `ServerWinMain` and performs full initialization (`ServerMode = TRUE`, `rsRefreshConfig`, `InitAll`, etc.) without waiting for any menu interaction. The `WM_COMMAND / ID_START` case in `WndProc` (line 26650) is an empty stub.

7. **TCP port selection is compile-time via `_LANGUAGE_*`.** There is no runtime port configuration at the network layer. Admins override this via `smConfig.dwServerPort` in `hotuk_server.ini` (checked before `TCP_SERVPORT` at `OnSever.cpp:636–639`).

8. **`CONNECTMAX` differs by build**: `64` (client), `1024` (server), `4096` (if `_W_DATA_SERVER` were defined — not in current project). Because `dwSendFrames[CONNECTMAX]` is an inline array inside `rsPLAYINFO` (`smPacket.h:1242`), the struct is a different size in each build. Do not serialize `rsPLAYINFO` across builds.

9. **`_W_DATA_SERVER` is a dead define.** It is referenced only in `src/network/transport/smwsock.h` (to set `CONNECTMAX = 4096`) but is never actually defined anywhere in the project — not in any header, not in the vcxproj. It would only take effect if manually added to a project configuration.

10. **The "DRZ Defines" comment in `NetType.h`** indicates that `_USE_DYNAMIC_ENCODE` and associated code is a community addition that is non-functional.

11. **`_SERVER_MODE_OLD` is the compatibility flag for old packet format validation.** With it disabled (current), the server runs `CheckItemForm()` on every dropped item. Old or modified clients that do not produce valid form codes will be flagged/blacklisted.

12. **`_WINMODE_DEBUG` is defined in two places**: `NetType.h:14` (unconditional) and `language.h:113` (under `_LANGUAGE_ENGLISH`). Both are currently active, creating a harmless duplicate definition.

13. **`rsServerConfig.ServerInventoryMode`, `UseRecorMemory`, `PotionMonitor` are all force-set to TRUE** in `rsRefreshConfig` regardless of what `hotuk_server.ini` says (`OnSever.cpp:1438–1440`). INI-file settings for these three fields are ignored.

14. **Language flags also affect gameplay rules**, not just strings. For example, `_LANGUAGE_PHILIPIN` adds the `_DEATH_PANALTY` define, and `_LANGUAGE_ENGLISH` without `_LANGUAGE_PHILIPIN` gets `TCP_SERVPORT = 10009`.

---

## Cross-References to Sibling Docs

- `docs/architecture/01-build-and-project-structure.md` — overall project structure and file layout
- `docs/networking/protocol-packets.md` — packet opcode table and packet struct layouts
- `docs/networking/client-netplay.md` — client-side network dispatch
- `docs/server/server-architecture.md` — server packet dispatcher and game loop detail
- `docs/server/database-and-sql.md` — SQL layer, DLL interface, database schemas
