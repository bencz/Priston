# System Overview — PTClassic (Priston Tale Classic)

> Historical document: several paths and pipeline descriptions below predate the
> current CMake/domain migration. Use [the current code map](code-map.md) and
> [render pipeline](render-pipeline.md) for the active implementation. The bundled
> `Dependency/` SDK was removed; it is not required by the current build.

## Purpose

This document provides a complete high-level map of the PTClassic codebase. The project is a retrofitted private-server distribution of the original Priston Tale MMORPG. A **single C++ source tree** (`src/`) compiles into both the game client (`game.exe`) and the dedicated server (`ServerRelease.exe` / `DebugServer.exe`). Toggling between the two targets is done entirely through the `_W_SERVER` preprocessor define. This document describes how that split works, names every major subsystem, explains runtime topology, lists key files, and cross-links to the sibling documents that cover each domain in depth.

---

## Key Files

| Path | Role |
|---|---|
| `runmap3d.sln` | Visual Studio solution — single project `runmap3d.vcxproj` that builds both client and server |
| `runmap3d.vcxproj` | MSBuild project; defines all six build configurations and compiles essentially the same file set for each |
| `src/app/WinMain.cpp` | Win32 entry point (`WinMain` at line 353). Branches to `ServerWinMain()` when `smConfig.WinMode < 0` (server mode). Contains the client message pump, IME handling, and `WndProc`. |
| `src/app/config/NetType.h` | Top-level feature flags (`_W_SERVER` is injected by MSBuild, not this file; this file holds toggle flags like `_NEW_ITEM_FORMCODE_`, `USE_NEW_FEATURES`, `_WINMODE_DEBUG`) |
| `src/network/transport/smwsock.h` / `src/network/transport/smwsock.cpp` | TCP socket wrapper (`smWINSOCK` class) used by every networked component |
| `src/network/protocol/smPacket.h` | All `smTRANSCODE_*` packet-opcode constants (over 200) and all network packet structs — the single-file protocol definition |
| `src/game/actors/character.h` / `src/game/actors/character.cpp` | Character struct (`smCHAR`, ~16 KLOC), pattern cache (`smPATTERN`), used by both client and server |
| `src/network/dispatch/netplay.h` / `src/network/dispatch/netplay.cpp` | Client networking: connecting to servers, packet dispatch, chat (~13 KLOC) |
| `src/app/playmain.h` / `src/app/playmain.cpp` | Client game loop body: stage loading, rendering orchestration, game-time clock |
| `src/game/world/playsub.h` / `src/game/world/playsub.cpp` | Client gameplay helpers: quit flow, save-on-exit, miscellaneous |
| `src/game/world/field.h` / `src/game/world/field.cpp` | Field/zone data structures and field-transition logic |
| `src/app/config/fileread.h` / `src/app/config/fileread.cpp` | All data-file parsers (`.ini`, `.inf`, `hotuk.ini`, `hotuk_server.ini`; 6,714 lines) |
| `src/persistence/characters/record.h` / `src/persistence/characters/record.cpp` | Character save/load: `TRANS_RECORD_DATA`, `GetUserDataFile()`, `rsRECORD_DBASE` |
| `src/server/OnSever.cpp` | Server core: `ServerWinMain` (line 26761), `SetupDefWindow` (line 540), field-level player management, packet dispatch (~36 KLOC) |
| `src/server/onserver.h` | Server-side constants: `AUTOPLAYER_MAX=2048`, field numbers, prime-item timers |
| `src/server/gameSQL.cpp` / `src/server/DllServer.cpp` | SQL logging thread, `PristonSQLDll.dll` integration |
| `src/server/svrEventSpawn.cpp` | Server-side monster spawn scheduler |
| `src/server/Svr_Damge.cpp` | Server-authoritative damage calculation |
| `src/server/PartySever.cpp` | Party management on server |
| `src/server/openlive.cpp` | Live player-list management |
| `src/network/transport/AreaServer.h` / `src/network/transport/AreaServer.cpp` | Client-side AreaServer connection and control thread (`AreaServer_ControlThread`) |
| `smd3d.h` (removed) | Mega-include header for the 3D engine subsystem |
| `smDsx.h` (removed) | `RenderDevice` class (DirectDraw4 + Direct3D Immediate Mode) |
| `smType.h` (removed; now `src/core/GameUnits.h`) | Fixed-point constants (`fONE=256`, `FLOATNS=8`), texture limits, clip flags |
| `smObj3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`) | `smOBJ3D` (mesh object), `smPOINT3D` (vertex with projection state) |
| `smStage3d.h` (removed; now `src/game/world/Stage.h`) | `smSTAGE3D` (map/terrain object) |
| `smRead3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`) | Model/stage loader (`smASE_Read`, `smSTAGE3D_ReadASE`) |
| `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`) | Renderer: near/far z, clipping, per-face rendering |
| `smd_format.h` (removed) | Binary layout of `.smd` / `.smb` files (authoritative documentation) |
| `src/HoBaram/` | "HoBaram" effect / UI / login subsystem (see below) |
| `src/sinbaram/` | "SinBaram" UI / gameplay subsystem (see below) |
| `src/game/social/clan/tjclan.cpp` | Clan system UI and protocol |
| `bin/Client/hotuk.ini` | Client configuration (screen mode, language region) |
| `bin/Server/hotuk_server.ini` | Server configuration (server code, max users, ODBC, GAME_SERVER list) |
| `bin/Server/GameServer/Monster/` | Per-monster `.inf` data files (EUC-KR, Korean keys) |
| `bin/Server/DataServer/userdata/` | Character save-data (binary `TRANS_RECORD_DATA` files, one per character, in subdirectories by hash) |
| `src/core/diagnostics/GameLog.h` | `Utils_Log` / `Utils_DeleteLogFiles` (`game.log`, `error.log`, `debug.log`) |
| `src/core/text/ScriptTokens.h` | `GetWord` / `GetString` byte-oriented script tokenizers |
| `src/app/resources/Script1.rc` | Win32 resource script (icons, server monitor menu/dialog, loading bitmaps) |
| `smrender/` | Standalone Win32 model viewer that reuses `smLib3d` directly |
| `smrender/README.md` | smrender build and usage documentation |
| `src/smtoase/README.md` | smtoase (SMD→ASE converter) documentation |

---

## Build Configurations

The project is built from a **single `.vcxproj`** file (`runmap3d.vcxproj`). The following configurations are defined:

| Configuration | Output binary | Key define(s) | Notes |
|---|---|---|---|
| `ClientRelease\|Win32` | `bin/Client/game.exe` | *(none extra)* | Optimised client; `TargetName=game` (vcxproj:105) |
| `Debug\|Win32` | `bin/Client/DebugClient.exe` | `_DEBUG` | Debug client; `TargetName=$(Configuration)Client` (vcxproj:97) |
| `DebugClient\|Win32` | *(VS default output dir)* | *(none explicitly)* | Minimal config block — no OutDir/TargetName override; output location is VS default |
| `ServerRelease\|Win32` | `bin/Server/ServerRelease.exe` | `_W_SERVER` | Optimised server; runs `copyServer.bat` post-build (vcxproj:320) |
| `DebugServer\|Win32` | `bin/Server/DebugServer.exe` | `_DEBUG`, `_W_SERVER` | Server debug build; runs `copyServer.bat` post-build (vcxproj:267) |
| `Release\|Win32` | `.\Release\` | `NDEBUG` | Legacy config |

The decisive compile-time define is **`_W_SERVER`**, which appears in `runmap3d.vcxproj:224` (DebugServer) and `vcxproj:274` (ServerRelease).

There is also **`_W_DATA_SERVER`** referenced in `src/network/transport/smwsock.h:70` which, when defined, raises `CONNECTMAX` from 1024 to 4096 for a dedicated DataServer mode. There is **no separate build configuration** for it in the `.vcxproj` — it would need to be manually injected as a preprocessor define. Only one reference to this define exists in the entire codebase.

### The WinMode Dispatch

At runtime both server and client binaries enter `WinMain` (`src/app/WinMain.cpp:353`). The server branch is at `src/app/WinMain.cpp:403-408`:

```cpp
#ifdef _W_SERVER
    if ( smConfig.WinMode<0 )
    {
        return ServerWinMain( hInst,  hPreInst, lpCmdLine, nCmdShow);
    }
#endif
```

`hotuk_server.ini` contains `*MODE SERVER` which sets `WinMode < 0`. `hotuk.ini` (client) contains `*MODE WINDOW` or `*MODE FULLSCREEN`. The `smConfigDecode()` function in `src/app/config/fileread.cpp` parses both files; the `#ifdef _W_SERVER` path reads `hotuk_server.ini` (`src/app/WinMain.cpp:388`).

`ServerWinMain` is declared `extern` at `src/app/WinMain.cpp:299` and defined at `src/server/OnSever.cpp:26761`. It calls `SetupDefWindow()` (`src/server/OnSever.cpp:540`) which creates the server window/tray icon, calls `rsRefreshConfig()`, `InitGameSocket(TRUE)`, `InitAll()`, and then binds on `TCP_SERVPORT` via `InitBindSock()` (`src/server/OnSever.cpp:636-639`).

---

## Runtime Topology

```
  ┌──────────────────────────────────────────────────────────────────────────┐
  │                        PLAYER MACHINE                                    │
  │                                                                          │
  │   game.exe (client)                                                      │
  │   ├── Login UI (HoBaram/HoLogin.cpp)                                     │
  │   │     connects to smWsockDataServer → InfoServer (TCP_SERVPORT)        │
  │   │     receives smTRANSCODE_SERVER_INFO with TRANS_SERVER_LIST          │
  │   └── in-game (GameMode == 2)                                            │
  │         smWsockServer       → GameServer  (port from TRANS_SERVER_LIST)  │
  │         smWsockDataServer   → DataServer  (port from TRANS_SERVER_LIST)  │
  │         smWsockUserServer   → UserServer  (port from TRANS_SERVER_LIST)  │
  │         smWsockExtendServer → ExtendServer(port from TRANS_SERVER_LIST)  │
  │         lpWSockServer_Area[0/1] → AreaServer (TCP_SERVPORT, on reconnect)│
  │         P2P: ConnectOtherPlayer() uses TCP_GAMEPORT=8180                 │
  └──────────────────────────────────────────────────────────────────────────
                │                     │                     │
        TCP_SERVPORT            TCP_SERVPORT          TCP_SERVPORT
          (e.g. 10003)                │                     │
                │                     │                     │
  ┌─────────────┴─────────────┐  ┌────┴──────────────┐  ┌──┴──────────────┐
  │  GameServer               │  │  AreaServer        │  │  DataServer     │
  │  ServerRelease.exe        │  │  (separate proc    │  │  (separate proc │
  │  src/server/OnSever.cpp   │  │   or same binary   │  │   or same)      │
  │  ├── player/monster mgmt  │  │   with different   │  │  bin/Server/    │
  │  ├── combat (Svr_Damge)   │  │   config)          │  │  DataServer/    │
  │  ├── spawn (svrEventSpawn)│  │  src/network/transport/AreaServer.h  │  │  userdata/      │
  │  ├── party (PartySever)   │  └────────────────────┘  └─────────────────┘
  │  ├── SQL log (DllServer)  │
  │  └── PristonSQLDll.dll    │
  │         │ ODBC            │
  │    SQL Server DB          │
  │                           │
  │  Clan.dll / clanmenu      │
  │  bin/Server/Clan.dll      │
  │  port configured in       │
  │  hotuk_server.ini         │
  └───────────────────────────┘
```

### Key Socket Globals

Declared in `src/network/dispatch/netplay.h:232-235`:

| Global | Role |
|---|---|
| `smWINSOCK *smWsockServer` | Primary game server socket (NPC/monster/item) |
| `smWINSOCK *smWsockDataServer` | Data/persistence server socket (also used as InfoServer initially) |
| `smWINSOCK *smWsockUserServer` | User-data exchange server socket |
| `smWINSOCK *smWsockExtendServer` | Field-extension server socket |
| `smWINSOCK *lpWSockServer_Area[2]` | Area server sockets (current + backup) for field transitions |

All four main socket pointers can point to the same server process if configured as a single-process deployment (they are set equal to `smWsockServer` when the IPs match, `src/network/dispatch/netplay.cpp:562-601`).

### Network Ports (`src/network/transport/smwsock.h:12-62`)

| Role | Port | Language define |
|---|---|---|
| `TCP_GAMEPORT` (P2P between clients) | **8180** | all |
| `TCP_SERVPORT` Korean | **10003** | `_LANGUAGE_KOREAN` |
| `TCP_SERVPORT` Korean test | **10009** | `_LANGUAGE_KOREAN` + `_TEST_SERVER` |
| `TCP_SERVPORT` Chinese | **10004** | `_LANGUAGE_CHINESE` |
| `TCP_SERVPORT` Taiwan | **10005** | `_LANGUAGE_TAIWAN` |
| `TCP_SERVPORT` Japanese | **10006** | `_LANGUAGE_JAPANESE` |
| `TCP_SERVPORT` Thai | **10008** | `_LANGUAGE_THAI` |
| `TCP_SERVPORT` English (default) | **10009** | `_LANGUAGE_ENGLISH` |
| `TCP_SERVPORT` Philippines | **10010** | `_LANGUAGE_ENGLISH` + `_LANGUAGE_PHILIPIN` |
| `TCP_SERVPORT` Vietnam | **10011** | `_LANGUAGE_VEITNAM` |
| `TCP_SERVPORT` Brazil | **10012** | `_LANGUAGE_BRAZIL` |
| `TCP_SERVPORT` Argentina | **10014** | `_LANGUAGE_ARGENTINA` |
| Clan server | **8080** | from `hotuk_server.ini` `*CLAN_SERVER` |

**Important:** `TCP_GAMEPORT` (8180) is used only for direct player-to-player connections (`ConnectOtherPlayer()` in `src/network/dispatch/netplay.cpp:5929`). All client-to-server connections use `TCP_SERVPORT`. The server binds on `TCP_SERVPORT` via `InitBindSock()` (not on `TCP_GAMEPORT`).

### Server Discovery and Port Assignment

The client connects initially to the InfoServer using `TCP_SERVPORT`. The InfoServer sends a `smTRANSCODE_SERVER_INFO` packet containing `TRANS_SERVER_LIST` (`src/network/protocol/smPacket.h:2394`). This struct contains `_TRANS_SERVER_INFO ServerInfo[TRANS_SERVER_MAX]` (`src/network/protocol/smPacket.h:2380`) where each entry holds three IP addresses (`szServerIp1/2/3`) and three port numbers (`dwServerPort1/2/3`).

The server populates this list from `hotuk_server.ini` entries (`src/app/config/fileread.cpp:2527-2556`):
- `*GAME_SERVER ServerName IP1 IP2 IP3` — ports default to `TCP_SERVPORT` (compile-time)
- `*CLAN_SERVER IP1 Port1 IP2 Port2` — ports read explicitly from config

The DataServer and UserServer ports are therefore determined at compile time via `TCP_SERVPORT`, not dynamically from the packet (unless overridden by `smConfig.dwDataServerPort`). The DataServer may run on the same process/port as the GameServer.

---

## Client Lifecycle

```
WinMain()                        src/app/WinMain.cpp:353
  Utils_DeleteLogFiles()
  initSinCos()                   — trig table setup (src/app/WinMain.cpp:385)
  smConfigDecode("hotuk.ini")    — parse client config (src/app/WinMain.cpp:390)
  DecodeCmdLine()                — server IP override from CLI (src/app/WinMain.cpp:394)
  InitializeCriticalSection()    — cSection, cDrawSection, cSection_Main
  [_W_SERVER branch, skipped for client]
  InitDirectSound()              — src/app/WinMain.cpp:410
  WinSizeX/Y/ColBit setup        — from smConfig (src/app/WinMain.cpp:415-417)
  [Window creation, RegisterClass, CreateWindow, ShowWindow]
  InitD3D(hwnd)                  — DirectDraw4 + D3D device creation (src/app/WinMain.cpp:629)
  InitGameSocket()               — WSA startup (src/app/WinMain.cpp:653)
  GameInit()                     — src/app/WinMain.cpp:3062 (allocates character arrays etc.)
  SetGameMode(1)                 — set GameMode=1 (title screen, src/app/WinMain.cpp:692)
  [main message pump]
    PlayD3D()                    — per-frame render + logic (src/app/WinMain.cpp:760 calls it)
    PlayRecvMessageQue()         — drain socket receive queue (src/app/WinMain.cpp:763)
    [on WM_QUIT] → GameClose() + quit
```

`GameMode` values (extern in `src/app/playmain.h:28`):

| Value | State |
|---|---|
| 0 | closed / shutdown |
| 1 | title / login screen (HoBaram HoLogin flow) |
| 2 | in-game |

`PlayD3D()` (`src/app/WinMain.cpp:2324`) calls into the 3D engine via `smPlayD3D()` (`src/app/WinMain.cpp:4227`), then delegates to the `sinbaram` UI overlay (`sinMain()`, `sinDraw()`), effect systems, and per-frame network sends.

---

## Server Lifecycle

The server binary also enters `WinMain` but branches to `ServerWinMain()` when `WinMode < 0`:

```
WinMain()                           src/app/WinMain.cpp:353
  initSinCos()
  smConfigDecode("hotuk_server.ini")  — src/app/WinMain.cpp:388
  DecodeCmdLine()
  [WinMode < 0 check]
  ServerWinMain()                   src/server/OnSever.cpp:26761
    SetupDefWindow()                — creates HWND/tray icon, src/server/OnSever.cpp:540
      ServerMode = TRUE
      rsRefreshConfig()             — apply hotuk_server.ini settings
      InitGameSocket(TRUE)          — WSA init for server
      InitAll()                     — allocate chrAutoPlayer array etc.
      InitBindSock(TCP_SERVPORT)    — bind accept socket
    [Windows message pump: PeekMessage/WaitMessage loop]
      [On WM_QUIT] → rsSaveCastleInfo(), CloseBindSock(), RemoveAll()
```

The server's receive dispatch is a large `switch(code)` on `smTRANSCODE_*` values throughout `src/server/OnSever.cpp`. The server creates separate worker threads for connected clients. Monster spawning runs via `svrEventSpawn`, party logic via `PartySever`, and player-list broadcast via `openlive`.

### InitLogSql

SQL is initialized within the server flow at `src/server/OnSever.cpp:11151` via `InitLogSql()`. This loads `PristonSQLDll.dll` dynamically and starts the SQL thread.

---

## Major Subsystems

### 1. smLib3d — 3D Rendering Engine

**Location:** `src/smLib3d/`

Custom real-time 3D engine written for Windows 9x/2000 era hardware using **DirectDraw 4** (surfaces, page-flipping) and **Direct3D Immediate Mode** (not retained mode). The dependency is `Dependency/DirectX8/DXSDK/` (DirectX 8 SDK headers; the runtime APIs used are from the DirectX 6–7 era).

Key classes:
- `RenderDevice` (`smDsx.h` (removed)) — wraps `IDirectDraw4`, `IDirect3DDevice2`; page-flip, render state management
- `smSTAGE3D` (`smStage3d.h` (removed; now `src/game/world/Stage.h`)) — terrain/map: vertex array, face array, UV links (`smTEXLINK`), area grid (256×256 cells of `WORD*`)
- `smOBJ3D` (`smObj3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`)) — individual mesh object; vertex array (`smVERTEX*`), bones (`smFRAME_POS`)
- `smPAT3D` — animated pattern (character/NPC model with skeleton)
- `smPATTERN` (`src/game/actors/character.h:81`) — pattern cache; array of `smDPAT[DPAT_MAX=2048]`, loads `.ini`/`.smd`/`.smb`

Fixed-point math: all world coordinates use **`fONE = 256`** (`FLOATNS = 8` shift bits) (`smType.h` (removed; now `src/core/GameUnits.h`)). A commented-out alternative (`fONE=512`, `FLOATNS=9`) exists at `smType.h:14-15`. Cell size is `SizeMAPCELL=64` raw units (`smType.h` (removed; now `src/core/GameUnits.h`)). Near/far clip: near=16 units, far=64×25=1600 units (`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`)).

**Model files:** `.smd` (binary dump of the C++ class layout; two magic strings distinguish character-model from stage). `.smb` files hold skeleton/bone data. See `smd_format.h` (removed) and `src/smtoase/README.md` for the exact binary layout with field-level documentation.

**Texture system:** `smTexture` singleton manages `MAX_TEXTURE` handles — **8000** on server, **5000** on client (`smType.h` (removed; now `src/core/GameUnits.h`)). BMP and JPEG supported via `smJpeg.cpp` (removed; now `src/assets/textures/ImageDecode.cpp`). The server loads textures because stage/collision data loading shares the same code paths, but never renders.

Material script flags (`smRead3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`)):

| Flag | Value | Meaning |
|---|---|---|
| `sMATS_SCRIPT_WIND` | 0x0001 | Wind animation |
| `sMATS_SCRIPT_WATER` | 0x0200 | Water surface |
| `sMATS_SCRIPT_NOTPASS` | 0x1000 | Non-traversable |
| `sMATS_SCRIPT_PASS` | 0x0800 | Explicitly passable |

See sibling doc: `docs/engine/` (to be written).

---

### 2. Gameplay — character.cpp / playmain.cpp / playsub.cpp

**Location:** `src/game/actors/character.cpp` (~16 KLOC), `src/app/playmain.cpp`, `src/game/world/playsub.cpp`

The `smCHAR` struct (declared in `src/network/protocol/smPacket.h`, built on `smCHAR_INFO`) is the universal entity for players, monsters, and NPCs — used identically on client and server. The server's `chrAutoPlayer` array (size `AUTOPLAYER_MAX=2048`, `src/server/onserver.h:4`) holds all connected/simulated entities per field.

On the **client**:
- `lpCurPlayer` (extern `smCHAR*`) — the local player
- `chrOtherPlayer[OTHER_PLAYER_MAX]` (`OTHER_PLAYER_MAX=1024`, `src/app/playmain.h:1`) — visible other players/monsters
- `scItems[DISP_ITEM_MAX]` (`DISP_ITEM_MAX=128`) — items visible on the ground

**Entity type discrimination** (`src/network/protocol/smPacket.h:500-502`):

| Constant | Value | Meaning |
|---|---|---|
| `smCHAR_STATE_NPC` | 0 | NPC |
| `smCHAR_STATE_ENEMY` | 1 | Monster |
| `smCHAR_STATE_USER` | 0x80 | Player character |

**Game world time** (`src/app/playmain.h:14-21`):
- `GAME_WORLDTIME_MIN = 800` ms — one in-game minute
- Day phases: `GAME_HOUR_DAY=4`, `GAME_HOUR_GLOW=22`, `GAME_HOUR_DARKNESS=23`, `GAME_HOUR_NIGHT=24`

**Stage/field management:**
- `smGameStage[2]` — double-buffered `smSTAGE3D*` (current + loading next)
- `StageField[2]` — `sFIELD*` meta-info for each stage slot
- Stage loading calls `LoadStage()` / `LoadStage2()` (`src/app/playmain.h:195-197`)

**Loop rate:** `PLAYCOUNT_PER_SECOND = 70` (`src/game/actors/character.h:12`) — all per-frame counters are calibrated to 70 Hz.

See sibling doc: `docs/gameplay/character-system.md`.

---

### 3. Networking — smwsock / netplay / smPacket

**Location:** `src/network/transport/smwsock.h`, `src/network/dispatch/netplay.h`, `src/network/protocol/smPacket.h`

The socket layer uses a **thread-per-connection** model (not `WSAAsyncSelect`). Each `smWINSOCK` (`src/network/transport/smwsock.h:142`) has:
- Separate receive and send threads (`hRecvThread`, `hSendThread`)
- 8 KB packet buffer (`smSOCKBUFF_SIZE = 8192`, `src/network/transport/smwsock.h:99`)
- Per-connection XOR-based packet encryption (`bEncXor`, `bDecXor`, `dwEncPacketCode`, `src/network/transport/smwsock.h:198-200`)
- Three send methods: `Send()` (plain), `Send2()` (XOR-encrypted), `Send3()` (encrypted + per-packet sequence tracking) — `src/network/transport/smwsock.h:210-212`
- A global array `smWSock[CONNECTMAX]` where `CONNECTMAX=1024` (server), 64 (client), or 4096 if `_W_DATA_SERVER`

The packet protocol uses 4-byte opcodes (`smTRANSCODE_*` in `src/network/protocol/smPacket.h`). All packets begin with `int size` + `DWORD code` (the opcode). The opcode space is divided into ranges:

| Opcode range | Domain |
|---|---|
| `0x38000000+` | OpenLive (billing/session control) |
| `0x48400000+` | System/connection packets |
| `0x48470000+` | Core game (move, attack, chat, item, party, warehouse…) |
| `0x5032xxxx` | Extended game packets (DataServer-routed: crafting, aging, skills, quests, clan…) |
| `0x50471xxx` | Admin/operator commands |
| `0x80010000` / `0x90010000` | Encrypted packet framing (`smTRANSCODE_ENCODE_PACKET`) |

Client-server packet flow for common operations:
```
Client → smTRANSCODE_PLAYDATA1       (0x48470010 — position update)
Server → smTRANSCODE_CONTINUEDATA    (0x48471004 — broadcast to neighbours)
Client → smTRANSCODE_ATTACKDATA      (0x48470030)
Server → smTRANSCODE_ATTACK_DAMAGE   (0x50322000)
Server → smTRANSCODE_ATTACK_RESULT   (0x50322020)
Client → smTRANSCODE_SAVECLIENT      (0x484700E8 — request save)
Server → smTRANSCODE_RECORDRESULT    (0x48470084 — save confirmation)
```

See sibling doc: `docs/networking/` (to be written).

---

### 4. Field System

**Location:** `src/game/world/field.h`, `src/game/world/field.cpp`

A "field" is a named zone/area. Each field is typed by `FIELD_STATE_*` constants (`src/game/world/field.h:29-44`):

| Constant | Value | Description |
|---|---|---|
| `FIELD_STATE_VILLAGE` | 0x100 | Town/village (safe zone) |
| `FIELD_STATE_FOREST` | 0x200 | Forest hunting area |
| `FIELD_STATE_DESERT` | 0x300 | Desert area |
| `FIELD_STATE_RUIN` | 0x400 | Ruins |
| `FIELD_STATE_DUNGEON` | 0x500 | Dungeon (also quest arena — `FIELD_STATE_QUEST_ARENA` is an alias) |
| `FIELD_STATE_IRON` | 0x600 | Iron Mine areas |
| `FIELD_STATE_ROOM` | 0x800 | Instance room |
| `FIELD_STATE_ICE` | 0x900 | Ice region |
| `FIELD_STATE_CASTLE` | 0xA00 | Bless Castle siege map |
| `FIELD_STATE_ACTION` | 0xB00 | SOD (Shrine of Destruction) |

Special field numbers (hard-coded in `src/server/onserver.h:40-50`):
- `rsSOD_FIELD = 30` — Shrine of Destruction
- `rsBABEL_FIELD = 27` — Babel Tower
- `rsKELVEZU_FIELD = 36` — Kelvezu area
- `rsMOKOVA_FIELD = 38` — Mokova area
- `rsCASTLE_FIELD = 33` — Bless Castle
- `rsACTION_FIELD = 39` — Action/PvP field
- `QUEST_ARENA_FIELD = 32` — Quest arena

Warp gates (`sWARPGATE`) store up to `FILED_GATE_MAX=12` exit gates (`src/game/world/field.h:1`). The `sFIELD` class aggregates monsters, NPCs, warp gates, and ambient sounds. Field background image type drives sky and lighting (`FIELD_BACKIMAGE_*` constants, `src/game/world/field.h:49-96`).

---

### 5. Effects — HoBaram and SinBaram

**HoBaram (`src/HoBaram/`)** is the older effect/UI subsystem, comprising:
- `HoLogin.cpp` — login screen, character-select UI, server-select logic; receives `TRANS_SERVER_LIST` and hands it to `sinbaram`
- `HoEffect.cpp` — basic screen effects
- `HoParticle.cpp` / `HoNewParticle.cpp` / `HoNewParticleMgr.cpp` — particle system
- `HoParty.cpp` — party status display
- `HoSky.cpp` — sky/background rendering
- `HoPhysics.cpp` — particle physics
- `HoOpening.cpp` — intro cinematic
- `LowLevelPetSystem.cpp` / `PCBangPetSystem.cpp` — pet systems
- `NewEffect/` — newer Lua-scripted effect pipeline (`PiScript.cpp`)

**SinBaram (`src/sinbaram/`)** is the newer, more comprehensive UI and gameplay subsystem:
- `sinMain.cpp` / `sinSubMain.cpp` — UI main loop, per-frame update (`sinInit`, `sinMain`, `sinDraw`, `sinClose`, `sinProc`)
- `sinInterFace.cpp` — main HUD and interface layout (`cSINBARAM_UI` class, `cInterFace`)
- `sinInvenTory.cpp` — inventory management (`cInvenTory`)
- `sinItem.cpp` / `sinShop.cpp` — item display and shop
- `sinSkill.cpp` / `sinSkillEffect.cpp` — skill system and visual effects
- `sinEffect.cpp` / `sinEffect2.cpp` — in-world effects
- `sinAssaParticle.cpp` / `AssaEffect.cpp` / `AssaParticle7.cpp` — the `Assa*` particle class family
- `sinQuest.cpp` / `HaQuest.cpp` — quest tracking
- `sinTrade.cpp` — player-to-player trade window
- `sinWarpGate.cpp` — warp gate UI
- `sinSOD2.cpp` — SOD event logic (client)
- `sinMsg.cpp` — server message display
- `sinCharStatus.cpp` — character status window

The `#define _SINBARAM` at `src/app/WinMain.cpp:1` gates the sinbaram include path.

---

### 6. Data-File System (fileread.cpp)

**Location:** `src/app/config/fileread.cpp` (6,714 lines), `src/app/config/fileread.h`

All game data is text-based (except cached `.inx` binary blobs). Files are **EUC-KR encoded** (Windows Korean code page 949). Korean keyword keys are prefixed with `*`. The parser function is `GetWord()` (reads whitespace-separated tokens) and `GetString()` (quoted strings).

#### hotuk.ini / hotuk_server.ini

Parsed by `smConfigDecode()`. The server variant additionally calls `rsRefreshConfig()` (via `SetupDefWindow`) for `#ifdef _W_SERVER` keys. Key server config keys (all have both Korean and English aliases parsed with `lstrcmp`/`lstrcmpi`):

| Korean key | English alias | C++ field | Notes |
|---|---|---|---|
| `*서버코드번호` | `*SERVER_CODE` | `rsServerConfig.ServerCode` | Numeric server ID |
| `*최대접속자수이` | `*MAX_USERS` | `rsServerConfig.ConnectUserMax` | Max concurrent users |
| `*테스트서버` | `*TEST_SERVER` | `rsServerConfig.TestSeverMode` | Enable test mode |
| `*자동캐릭터생` | `*SERVER_AUTOPLAY` | `rsServerConfig.AutoPlayer` | Enable auto-play NPC |
| `*금지IP` | `*DISABLE_IP` | `rsServerConfig.DisableIP[]` | IP range ban |
| `*허용IP` | `*ENABLE_IP` | `rsServerConfig.EnableIP[]` | IP whitelist |
| `*관리자IP` | `*ADMINISTRATOR_IP` | `rsServerConfig.AdminIP[]` | Admin IP range |
| `*로그인서버IP` | `*LOGIN_SERVER_IP` | `rsServerConfig.LoginServerIP[]` | Login server IPs |
| `*시작필드번호` | `*START_FIELD` | `rsServerConfig.FixedStartField` | Override start field |
| `*서버인벤토리` | `*SERVER_INVENTORY` | `rsServerConfig.ServerInventoryMode` | Server-side inventory |
| `*백업경로이름` | `*BACKUP_PATH` | `rsServerConfig.szBackupPath` | Backup directory |
| `*퀘스트비활성` | `*DISABLE_QUEST` | `rsServerConfig.Disable_Quest` | Quest disable flag |
| *(Korean)* | `*GAME_SERVER` | `TransServerList.ServerInfo[cnt]` | ServerName IP1 IP2 IP3 (ports = TCP_SERVPORT) |
| *(Korean)* | `*CLAN_SERVER` | `TransServerList.ServerInfo[cnt]` | IP1 Port1 IP2 Port2 (explicit ports) |

Event flags follow the same pattern: `*크리스마스_이벤트` / `*EVENT_CHRISTMAS` → `rsServerConfig.EVENT_Christmas`, etc. (see `src/app/config/fileread.cpp:1700-2350` for the full enumeration).

#### Monster `.inf` Files

Located at `bin/Server/GameServer/Monster/`. Each file describes one monster type. Parsed by `smCharDecode()` in `src/app/config/fileread.cpp`. Sample fields (from `4_Hopy.inf`):

| Korean key | Meaning | C++ variable |
|---|---|---|
| `*속성` | Attribute class | `smCHAR_MONSTER_INFO` |
| `*모델파일` | Model file path (`.INI`) | `szModelFile` |
| `*화면보너스` | Screen/bonus values | display bonus |
| `*이름` | Korean name string | `szName` |
| `*Name` | English name string | `szName` (English) |
| `*등급` | Monster grade/tier | grade field |
| `*선공코드` | Aggro attack code | aggro code |
| `*활동시간` | Activity time | activity time flags |
| `*범위` | Spawn range min/max | range |
| `*지능` | Intelligence (1-10) | IQ field |
| `*품성` | Alignment (Good/Neutral/Evil) | alignment |
| `*시야` | Vision distance (1M=27 units) | sight range |
| `*생명력` | HP | `Life` |
| `*공격력` | Attack power | `AttackPower` |
| `*방어율` | Defence rate (%) | defence |
| `*방어도` | Defence value | defence value |

#### Model `.ini` Files

Parsed by `smModelDecode()` / `AddModelDecode()`. These reference `.smd`/`.smb` model files and define motion tables. Motion command words are Korean strings (`src/app/config/fileread.cpp:133-178`):

| Korean keyword | Motion type |
|---|---|
| `달리` | Run |
| `*서있기` / `*기립` | Stand |
| `*앉다` | Sit/Walk |
| `공격` | Attack |
| `죽기` / `죽다` | Death |
| `타격` / `맞았다` / `피격` | Hit/damage received |
| `기술` | Skill |

Parsed motion data stored in `smMOTIONINFO` array within `smMODELINFO`. Cache: after parsing, the result is written to a `.inx` binary cache file (`src/app/config/fileread.cpp:947-953`), XOR-encoded via `ModelKeyWordEncode()`. If the `.inx` exists but has the wrong size (`sizeof(smMODELINFO)`) it is ignored and the `.ini` is re-parsed.

---

### 7. Character Save System

**Location:** `src/persistence/characters/record.h`, `src/persistence/characters/record.cpp`, `src/server/OnSever.cpp`

Character data is stored in flat binary files (one per character). The file path format is:

```
DataServer\userdata\{GetUserCode(name)}\{name}.dat
```

where `GetUserCode()` returns a numeric hash of the character name for directory bucketing, and `szRecordUserDataDir = "userdata"` (`src/persistence/characters/record.cpp:30`). The server binary runs from `bin/Server/` so the full path on disk is `bin/Server/DataServer/userdata/{code}/{name}.dat`.

The file contains a binary dump of `TRANS_RECORD_DATA` (`src/persistence/characters/record.h:137`):

```cpp
struct TRANS_RECORD_DATA {
    int size, code;
    char szHeader[8];           // "RC 1.50" (src/persistence/characters/record.cpp:27)
    smCHAR_INFO smCharInfo;     // stats, inventory, equipment
    sGAME_SAVE_INFO GameSaveInfo;
    sTHROW_ITEM_INFO ThrowItemInfo[THROW_ITEM_INFO_MAX];  // dropped items
    int ThrowItemCount;
    int ItemCount;
    int ItemSubStart;
    int DataSize;
    BYTE Data[ sizeof(sRECORD_ITEM)*RECORD_ITEM_MAX ];    // item array
};
```

This is **not** a raw `smCHAR_INFO` dump — it wraps `smCHAR_INFO` inside a larger struct that also includes dropped items and additional game-save metadata. Load function: `src/persistence/characters/record.cpp:26102` (`fread`); save: `src/persistence/characters/record.cpp` (`rsRecordMemoryBuffToFile`).

Additional data directories (`src/persistence/characters/record.cpp:31-35`):
- `DataServer\userdata_backup\` — backup copies
- `DataServer\userinfo\` — per-account character list (up to 6 chars)
- `DataServer\warehouse\` — warehouse storage
- `DataServer\deleted\` — deleted character archive
- `PostBox\` — mailbox items

---

### 8. Server SQL and DLL System

**Location:** `src/server/DllServer.cpp`, `src/server/DllServer.h`, `src/server/gameSQL.cpp`

The server uses `PristonSQLDll.dll` (in `bin/Server/`) for all database operations. The DLL is loaded at runtime (`LOAD_DLL_SQL`). Operations are queued into a ring buffer (`LOG_SQL_BUFF_MAX=2048`) and processed by a dedicated SQL thread (`hLogSqlThread`). Key billing/log codes (`src/server/DllServer.h:8-50`):

| Code | Value | Meaning |
|---|---|---|
| `LOG_SQL_LOGIN` | 0 | User login record |
| `LOG_SQL_LOGOUT` | 3 | User logout record |
| `GAMELOG_SQL_LOGIN` | 0x100 | Game login event |
| `GAMELOG_SQL_LOGOUT` | 0x101 | Game logout event |
| `BILLING_SQL_LOGOUT` | 0x201 | Billing logout |

SQL is used only for login audit, billing, and clan records — not for character data (which is in flat files).

---

### 9. Anti-Cheat / Security

See dedicated doc: `docs/systems/anticheat-and-security.md`.

Briefly: the client links against optional `nProtect GameGuard` (`_npGAME_GUARD`), `XTrap D5` (`_XTRAP_GUARD_4_CLIENT`), and `XignCode` (`_XIGNCODE_CLIENT`). These are guarded by `#ifdef` throughout `src/app/WinMain.cpp`. The server performs server-side crack detection via `cracker.cpp` (removed) (`TRANS_FIND_CRACKER`); combat integrity comes from server-side validation of attack packets (`src/Server/Svr_Damge.cpp`).

---

### 10. Clan System

**Location:** `src/TJBOY/clanmenu/`

The clan system is implemented as a self-contained UI module authored by "TJBOY". Files: `tjclan.cpp`, `cE_*.cpp` (various clan menu screens). The clan server is a separate executable (`bin/Server/Clan.dll` or separate process) configured in `hotuk_server.ini` as:

```
*CLAN_SERVER  localhost  8080  localhost  8080
```

Ports are parsed explicitly from config (unlike `*GAME_SERVER` which uses `TCP_SERVPORT`). Clan opcode family: `smTRANSCODE_EFFECT_CLANMGR` (`0x48479000`), `smTRANSCODE_CLAN_SERVICE` (`0x50320C00`), `smTRANSCODE_CLAN_UPDATE` (`0x50320C10`).

---

### 11. Localization

See dedicated doc: `docs/systems/localization.md`.

Language is selected at compile time via `_LANGUAGE_*` defines (Korean, Chinese, Taiwan, Japanese, English, Thai, Vietnam, Brazil, Argentina, Philippines). Language-specific string tables are in `src/Language/English/` (other languages are header files for the same slot). Japanese character handling uses JTS (`src/Language/jts.cpp`). All game data files are EUC-KR; English and other locales use adapted headers.

---

### 12. Tools

- **smtoase** (`src/smtoase/`) — converts binary `.smd`/`.smb` model files to ASCII `.ase` (3ds Max format). See `src/smtoase/README.md`.
- **smrender** (`smrender/`) — Win32 model/stage viewer reusing `smLib3d`. See `smrender/README.md`.
- **PriTaTor** (`bin/Server/PriTaTor_1.8.857.exe`) — server admin/control tool (binary only, no source).
- **ControllerUser.exe** (`bin/Server/ControllerUser.exe`) — server controller (binary only).
- **WebServer** (`bin/WebServer/`) — see `docs/web/webserver-billing.md`.

---

## Client-vs-Server Code Split Details

The `#ifdef _W_SERVER` / `#else` pattern appears throughout the shared files. Examples:

- `src/app/config/fileread.cpp:35-43` — server allocates 1024 NPC message slots; client only 32
- `src/app/config/fileread.cpp:929-933` — if not server and no debug mode, `quit = TRUE` on model decode failure
- `smType.h` (removed; now `src/core/GameUnits.h`) — `MAX_TEXTURE` is 8000 server vs 5000 client
- `src/server/OnSever.cpp:53-58` — chat anger-monster strings only exist on server
- `src/server/DllServer.cpp:40` — `PristonSQLDll.h` included only under `_W_SERVER`
- `src/network/transport/smwsock.h:68-85` — `CONNECTMAX` is 1024 server (or 4096 if `_W_DATA_SERVER`), 64 client

On the server, all rendering code is compiled in but never exercised (the `WinMode < 0` branch never reaches `InitD3D`). The server uses the engine code for map/collision data loading (`smSTAGE3D_ReadASE`, `smMAP3D_ReadASE`) but does no rendering. This is why DirectDraw/D3D are still linked in both server configurations.

---

## Connection and Dependency Graph (Subsystem Level)

```
Winmain.cpp
  ├── smLib3d (engine)
  │     ├── smDsx      (DirectX device)
  │     ├── smObj3d    (mesh)
  │     ├── smStage3d  (terrain)
  │     ├── smRead3d   (file loader)
  │     ├── smRend3d   (renderer)
  │     ├── smTexture  (texture cache)
  │     └── smMap3d    (collision/area grid)
  ├── character.cpp    (smCHAR, smPATTERN)
  ├── fileread.cpp     (all .ini/.inf parsers → smCHAR_INFO, smMODELINFO, smCONFIG)
  ├── netplay.cpp      (smWINSOCK wrappers, packet dispatch)
  │     └── smwsock    (TCP layer)
  ├── record.cpp       (TRANS_RECORD_DATA save/load, GetUserDataFile)
  ├── playmain.cpp     (game loop, stage load, camera)
  │     └── field.cpp  (sFIELD, zone transitions)
  ├── HoBaram/         (login UI, particles, sky, pets)
  │     └── HoLogin.cpp  (server selection, character select)
  ├── sinbaram/        (in-game UI, inventory, shop, skills, effects)
  ├── TJBOY/clanmenu/  (clan system)
  ├── Server/          (#ifdef _W_SERVER — server logic)
  │     ├── OnSever.cpp       (ServerWinMain, SetupDefWindow, player/monster management)
  │     ├── DllServer.cpp     (SQL DLL integration)
  │     ├── svrEventSpawn.cpp (monster spawning)
  │     ├── Svr_Damge.cpp     (damage calculation)
  │     └── PartySever.cpp    (party EXP share)
  ├── damage.cpp       (damage helpers, shared client+server)
  ├── SkillSub.cpp     (skill computation helpers)
  ├── AreaServer.cpp   (client-side area-server connection thread)
  ├── Sound/           (DirectSound wave playback)
  ├── nprotect/        (GameGuard/XTrap integration)
  └── Shared/src/      (logging, filesystem utils)
```

---

## Non-Obvious Conventions and Gotchas

1. **Fixed-point arithmetic everywhere.** World units are integer multiples of `fONE=256`. Divide by `fONE` to get "real" units. A map cell is `SizeMAPCELL=64` raw units, so `64/256 = 0.25` world metres per cell. NPC sight range 240 from `.inf` ≈ 240/27 ≈ 8.9 cells.

2. **`TCP_GAMEPORT 8180` is NOT the game server port.** It is only used for direct player-to-player connections (`ConnectOtherPlayer()` at `src/network/dispatch/netplay.cpp:5929`). All client-to-server connections use `TCP_SERVPORT`. The server binds its accept socket on `TCP_SERVPORT` (`src/server/OnSever.cpp:639`).

3. **Magic number `8080` for Clan server port** — hard-coded in `hotuk_server.ini` as `*CLAN_SERVER localhost 8080 localhost 8080`. Unlike `*GAME_SERVER` entries (which inherit `TCP_SERVPORT`), the clan server port is read directly from config.

4. **Item encryption codes** — three generations of item authentication codes: `_NEW_ITEM_FORMCODE_`, `_NEW_ITEM_FORMCODE2`, `_NEW_ITEM_FORMCODE3` (for different regional builds). All defined in `src/app/config/NetType.h`.

5. **`_WINMODE_DEBUG` in NetType.h** — this define is always active in the current source, enabling `_DEBUG_SOCKET` mode. It does NOT control the `_DEBUG` symbol (that comes from MSBuild).

6. **Server binary is named after config, not compile** — `DebugServer.exe` and `ServerRelease.exe` are both compiled with `_W_SERVER`. The server mode is activated at runtime by `*MODE SERVER` in `hotuk_server.ini`. Without that file (or with `*MODE WINDOW`), the same binary would attempt to run as a client.

7. **`PLAYCOUNT_PER_SECOND = 70`** (`src/game/actors/character.h:12`) — the game logic loop targets 70 Hz. All per-frame counters are calibrated to this.

8. **`OTHER_PLAYER_MAX = 1024`** (client) vs **`AUTOPLAYER_MAX = 2048`** (server). The client can see at most 1024 other entities simultaneously. The server tracks up to 2048 per field (`src/server/onserver.h:4`).

9. **`.inx` binary cache.** `smModelDecode()` in `src/app/config/fileread.cpp` writes a binary cache (`.inx` extension) after parsing a model `.ini`. On subsequent loads it reads the `.inx` directly — XOR-obfuscated with a checksum of the filename. If the `.inx` exists but has the wrong size (`sizeof(smMODELINFO)`) it is ignored and the `.ini` is re-parsed.

10. **Korean keywords have both Korean and English aliases** in `hotuk_server.ini` parsing (`src/app/config/fileread.cpp:1259-2350`). Either the `lstrcmp` Korean form or the `lstrcmpi` English form triggers the same config field. This was added for international deployments.

11. **Packet send modes.** `smWINSOCK::Send()` = raw; `Send2()` = XOR-encrypted; `Send3()` = XOR + per-packet sequence tracking. Client→Server important packets use `Send3`. Broadcast to nearby players on server uses `Send` or `Send2`.

12. **`WM_CALLMEMMAP` (`WM_USER+3`)** (`src/app/WinMain.cpp:86`) — a custom Windows message posted from the VoIP subsystem (`TJBOY/Park` module) to trigger `PacketParsing()` for voice-chat packets delivered via shared memory map (`vrun2.dat` / `vrun.dat`).

13. **AreaServer connection uses TCP_SERVPORT, not TCP_GAMEPORT.** `lpWSockServer_AreaTemp = smConnectSock3(lpBuff, TCP_SERVPORT)` (`src/network/transport/AreaServer.cpp:175`). The AreaServer is the server responsible for map-segment hand-off when a player crosses a field boundary. The client maintains two `lpWSockServer_Area[0/1]` connections for seamless transitions.

14. **Four server socket connections, not two.** The document originally mentioned only `smWsockServer` and `smWsockDataServer`. In fact there are four: additionally `smWsockUserServer` (user data exchange) and `smWsockExtendServer` (field extension). All four may point to the same server process in a single-machine deployment.

15. **Character save format is `TRANS_RECORD_DATA`, not raw `smCHAR_INFO`.** The binary file contains a header (`"RC 1.50"`), a full `smCHAR_INFO`, additional `sGAME_SAVE_INFO`, dropped-item info, and a flat item array. Size is `sizeof(TRANS_RECORD_DATA)` as written by `fwrite` at `src/persistence/characters/record.cpp:2868+`.

16. **`DebugClient|Win32` configuration has no explicit output path.** Unlike `Debug|Win32` (which sets `OutDir=bin/Client/` and `TargetName=DebugClient`), the `DebugClient|Win32` config only specifies `PlatformToolset=v143` — it will use Visual Studio default output directories. The `DebugClient.exe` that exists in `bin/Client/` was produced by the `Debug|Win32` configuration.

---

## Cross-References to Sibling Documents

| Document | Content |
|---|---|
| `docs/gameplay/character-system.md` | `smCHAR` struct fields, stats, job system, skills |
| `docs/data/npc-script-format.md` | NPC dialogue/script data files |
| `docs/systems/anticheat-and-security.md` | GameGuard, XTrap, XignCode, cracker detection |
| `docs/systems/localization.md` | Language defines, EUC-KR encoding, JTS |
| `docs/web/webserver-billing.md` | WebServer billing integration |
| `src/smtoase/README.md` | Binary `.smd`/`.smb` format (authoritative) |
| `smrender/README.md` | smLib3d model viewer build/usage |
| `smd_format.h` (removed) | C struct definitions for `.smd`/`.smb` binary layout |

Planned sibling documents (not yet written):
- `docs/engine/smlib3d.md` — 3D engine deep dive
- `docs/networking/packet-protocol.md` — full packet opcode table
- `docs/server/server-architecture.md` — server internals, SQL, spawn system
- `docs/gameplay/field-and-zones.md` — sFIELD, zone transitions, SOD/castle
- `docs/data/monster-inf-format.md` — `.inf` field-by-field table
