# Client Networking (netplay)

## Purpose

`src/network/dispatch/netplay.cpp` (12,850 lines) and its header `src/network/dispatch/netplay.h` implement the entire client-side networking stack for the game client (game.exe). This layer sits on top of the raw Winsock wrapper in `src/network/transport/smwsock.cpp`/`src/network/transport/smwsock.h` and is responsible for:

- Establishing and maintaining TCP connections to up to four distinct server roles (main game server, data server, user/player server, extended server) plus optional area servers.
- Dispatching every inbound packet through a single large `switch` statement keyed on the 32-bit opcode in each packet header.
- Exposing typed send helpers (one per logical game action) that serialize data into the correct `TRANS_*` struct and push it to the appropriate socket.
- Enforcing anti-cheat constraints (checksum validation, memory scan response, hack-detection triggers, packet replay detection) on the client side.
- Managing secondary concerns: chat buffering and rendering, position broadcasting, character data loading/saving lifecycle, and the peer-to-peer "other player" connection code (largely disabled in PTClassic-master).

The file is compiled in both client and server builds — large blocks are `#ifndef _W_SERVER` / `#ifdef _W_SERVER` guarded. This document covers the **client** path only.

---

## Key Files

| Path | Role |
|---|---|
| `src/network/dispatch/netplay.cpp` | All client networking logic, 12,850 lines |
| `src/network/dispatch/netplay.h` | Declarations of every exported send helper, extern socket pointers, constants |
| `src/network/transport/smwsock.cpp` | Winsock wrapper: thread-pool send/recv, packet framing, encode/decode helpers |
| `src/network/transport/smwsock.h` | `smWINSOCK` class, `smTHREADSOCK` struct, thread pool constants, `CONNECTMAX` |
| `src/network/protocol/smPacket.h` | All `smTRANSCODE_*` opcode defines, all packet structs (`TRANS_*`, `smTRANS_*`, `rsPLAYINFO`, etc.) |
| `src/app/config/NetType.h` | Top-level compile-time feature flags (`_W_SERVER`, `_WINMODE_DEBUG`, `USE_NEW_SQLFUNCTIONS`, `_USE_DYNAMIC_ENCODE`, etc.) |
| `src/platform/settings/smReg.cpp` | Registry/file-based config persistence (`ptReg.rgx`) — stores server IP/port between sessions |
| `src/platform/settings/smreg.h` | Declares `GetRegString()`, `SetRegString()`, `DeleteRegValue()` |
| `src/network/transport/AreaServer.cpp` | Area server control thread, `RecvAreaServerMap()`, `lpWSockServer_Area[]` management |
| `src/network/transport/AreaServer.h` | Minimal header for AreaServer |
| `src/app/WinMain.cpp` | Window procedure — dispatches `SWM_RECVSUCCESS` (WM_USER+11) to `RecvPlayData()` |

---

## Architecture Overview

```
Game loop (playmain.cpp)
    └─ NetWorkPlay()              netplay.cpp:6126, called every frame tick
           ├─ ConnectServer_Main()     (first tick only, netplay.cpp:528)
           ├─ rsMainServer.Init()      (first tick, netplay.cpp:6152)
           ├─ SendPlayDataToServer()   (every PLAYSERVER_SENDCOUNTER=70 ticks, netplay.cpp:6246)
           ├─ lpCurPlayer->MakeTransPlayData() (when PlayBuffCnt&0x3F==0 AND 400ms elapsed)
           ├─ TransCheckNetwork()      (every 0x200=512 ticks, netplay.cpp:6327)
           └─ PlayRecvMessageQue()     ← drains the inbound deferred queue (netplay.cpp:6095)

Inbound thread pool (smwsock.cpp)
    smTransRecvThreadProc (up to 10 client recv threads)
        recv() → assemble frame → SendMessage(hMsgWnd, SWM_RECVSUCCESS, pData, 0)
                                                     ↓ (Winmain.cpp:1073)
            RecvPlayData(pData)                      (netplay.cpp:6032)
                └─ rsMainServer.RecvMessage(pData)   (netplay.cpp:1482, the big switch)
```

---

## smWINSOCK (src/network/transport/smwsock.h:142)

The core Winsock abstraction. Each live TCP connection is represented by one `smWINSOCK` instance. The global array `smWSock[CONNECTMAX]` holds all instances:

| Build | `CONNECTMAX` |
|---|---|
| Client (`!_W_SERVER`) | 64 |
| Game server (`_W_SERVER`, not `_W_DATA_SERVER`) | 1024 |
| Data server (`_W_SERVER` + `_W_DATA_SERVER`) | 4096 |

### Key Fields (smwsock.h:142-228)

| Field | Type | Meaning |
|---|---|---|
| `sock` | `SOCKET` | Underlying OS socket handle |
| `MyPoint` | `smWINSOCK *` | Self-pointer used as identity token |
| `MyNum` | `DWORD` | Index into `smWSock[]` |
| `ExtData1..4` | `void *` | Caller-attached data; client sets `ExtData1 = smCHAR *` for peer connections |
| `smRecvState / smSendState` | `smTHREADSOCK` | Per-socket I/O state (including 8192-byte `Buff`) |
| `lpsmRecvRoute / lpsmSendRoute` | `smTHREAD_ROUTE *` | Which pool thread currently owns this socket |
| `online / status` | `int` | Connection liveness flags |
| `szIPAddr[16]` | `char[]` | Dotted-decimal IP of remote end |
| `dwPort` | `DWORD` | Remote port |
| `dwLastRecvTime` | `DWORD` | Timestamp of most recent successful receive (ms via `GetCurrentTime()`) |
| `dwDeadLockTime` | `DWORD` | Last heartbeat time (watchdog) |
| `WaitReadMessage` | `int` | Pending read count; `-1` = remote closed connection |
| `PostReadMessage` | `int` | Posted read message count |
| `PacketSendQueCnt` | `int` | Number of this socket's packets in the global `PacketSendQue[]` |
| `EncPacketSendCount` | `int` | Running counter for outbound encrypted packet sequence numbers (starts at 0x0010) |
| `EncPacketRecvCount` | `int` | Highest inbound encrypted sequence number seen |
| `EncRecvPackets[ENC_PACKET_REC_MAX=16]` | `int[]` | Ring buffer of last 16 received encrypted packet sequence numbers (replay detection) |
| `EncRecvPacketCnt` | `int` | Running index into `EncRecvPackets[]` |
| `ConnectDirection` | `int` | 0 = accepted (server called us), 1 = dialled (we called server) |
| `dwEncPacketCode` | `DWORD` | Current XOR key base for `Send2` (`smTRANSCODE_ENCODE_PACKET = 0x80010000` default) |
| `bEncXor / bDecXor` | `BYTE` | Per-byte XOR for `EncodePacket2`/`DecodePacket2`; set by `_PACKET_PASS_XOR` define or zero |
| `RecvPacketCount / SendPacketCount` | `int` | Diagnostic counters |

### Key Methods (smwsock.h:204-227)

| Method | Signature | Behavior |
|---|---|---|
| `ConnectSock` | `int ConnectSock(char *szIP, WORD port)` | Blocking TCP connect; calls `CreateTransThread(TRANSMODE_DUAL)` on success |
| `Send` | `int Send(char *SendData, int len, int ImpMode=0)` | Primary: copies into `smSendState.Buff` and wakes send thread. Overflow (when send slot busy and `ImpMode`): calls `PushPacketSendQue()` into global 256-slot ring |
| `Send2` | `int Send2(char *SendData, int len, int ImpMode=0)` | Encodes with `EncodePacket2()` then calls `Send()`. The `fnEncodePacket` dynamic path is hardcoded NULL (smwsock.cpp:1605, `//DRZ_EDIT`) |
| `Send3` | `int Send3(char *SendData, int len, int ImpMode=0)` | Encodes with `EncodePacket()` (not Packet2), uses `smTRANSCODE_ENCODE_PACKET` opcode tag; used for area server initial player-info send |
| `CloseSocket` | `int CloseSocket()` | Closes socket, zeros thread routes, clears send queue |
| `ReconnectSock` | `int ReconnectSock()` | Reconnect using stored `szIPAddr`/`dwPort` |
| `CreateTransThread` | `int CreateTransThread(int Mode)` | Assigns socket to a recv/send thread from the pool |
| `CheckEncRecvPacket` | `int CheckEncRecvPacket(int RecvCount)` | Returns TRUE if sequence number already seen in `EncRecvPackets[]` (replay) |
| `PushEncRecvPacket` | `int PushEncRecvPacket(int RecvCount)` | Records sequence number in ring buffer; updates `EncPacketRecvCount` to max seen |

---

## Thread Pool (src/network/transport/smwsock.cpp:49-75)

### Client Constants

```cpp
// smwsock.cpp:61-68
TRANS_THREAD_SEND_MAX  = 30     // send worker threads
TRANS_THREAD_RECV_MAX  = 10     // recv worker threads
TRANS_WAIT_QUE_MAX     = 512    // socket wait queue (power-of-2 ring)
PACKET_SEND_QUE_MAX    = 256    // overflow send queue slots
smSOCKBUFF_SIZE        = 8192   // max packet size in bytes (smwsock.h:99)
TRANS_LOST_TIME        = 15000  // thread stall timeout ms
```

### Send Path (smwsock.cpp:1524)

1. Caller calls `smWINSOCK::Send()`.
2. **Primary path**: If `smSendState.Sucess==TRUE` (slot free), packet is copied into `smSendState.Buff` directly; `smSendState.Sucess = FALSE`; send thread is woken (`ResumeThread` or `SendThreadRoute`).
3. **Overflow path**: If send slot is busy and `ImpMode != 0`, packet is pushed into global `PacketSendQue[PacketSendQuePush & PACKET_SEND_QUE_MASK]` (circular 256-slot array, protected by `cPacketQueSection` critical section). Socket is then queued in `smWaitSendSocketQue[]` to be serviced by a `smTransSendThreadProc` thread.
4. `Send2()` wraps with `EncodePacket2()` before calling `Send()`.
5. `Send3()` wraps with `EncodePacket()` before calling `Send()`.

### Receive Path (smwsock.cpp:245)

1. WSA FD_READ event increments `smRecvState.NewData`; wakes or assigns a `smTransRecvThreadProc` thread.
2. Recv thread calls `recv()` in a loop, assembling bytes. After first 8 bytes arrive, `RecvLen = ((int *)szBuff)[0]` (the packet `size` field); `RecvCode = ((int *)szBuff)[1]` (the opcode).
3. Loop continues until `BuffCnt >= RecvLen`.
4. Complete packet is copied into `SockInfo->Buff`; `SendMessage(hMsgWnd, SWM_RECVSUCCESS, (WPARAM)SockInfo, 0)` fires synchronously on the main thread.
5. Multiple packets in a single `recv()` call are handled: remaining bytes are `memmove`-d to start of buffer and the loop continues.
6. Window procedure in `Winmain.cpp:1073` handles `SWM_RECVSUCCESS` → calls `RecvPlayData((smTHREADSOCK *)wParam)`.

### Packet Framing

Every packet is a flat C struct with `int size; int code;` as the **first 8 bytes**:

```
Bytes 0-3: size   (total packet length including these 8 bytes)
Bytes 4-7: code   (smTRANSCODE_* opcode, or encrypted opcode tag)
Bytes 8+:  payload
```

Overflow guard: if `RecvLen < 0` or `RecvLen > smSOCKBUFF_SIZE (8192)` or `BuffCnt > smSOCKBUFF_SIZE`, the socket is closed and `smTransRecvErrorDisCnt++` (smwsock.cpp:392-412).

---

## Socket Roles and Global Pointers (netplay.cpp:182-185)

```cpp
smWINSOCK *smWsockServer      = 0;  // Main server: NPC data, monsters, field state, chat routing
smWINSOCK *smWsockDataServer  = 0;  // Data server: character save/load, item verification
smWINSOCK *smWsockUserServer  = 0;  // User/player server: real-time player positions, animation
smWINSOCK *smWsockExtendServer= 0;  // Extended server for large field populations
```

In single-server deployments all four pointers alias the **same** `smWINSOCK`. `ConnectServer_Main()` (netplay.cpp:528) checks each IP against the main server IP; if they match, the pointer is aliased rather than creating a new connection. Code that sends to multiple servers must check for equality to avoid duplicate sends (e.g., `if (smWsockExtendServer && smWsockExtendServer!=smWsockServer)`).

Area servers:
- `lpWSockServer_Area[0..1]` — raw area server connections (managed in `src/network/transport/AreaServer.cpp`)
- `lpWSockServer_DispArea[0..1]` — display-routing view (may alias Area[0/1] or both point to same socket when zones share a server)

### Server Code Constants (netplay.h:273-278)

```cpp
#define PLAY_SERVER_CODE_MAIN    1   // smWsockServer
#define PLAY_SERVER_CODE_USER    2   // smWsockUserServer
#define PLAY_SERVER_CODE_EXTEND  3   // smWsockExtendServer (falls back to smWsockUserServer)
#define PLAY_SERVER_CODE_AREA1   11  // lpWSockServer_DispArea[0]
#define PLAY_SERVER_CODE_AREA2   12  // lpWSockServer_DispArea[1]
```

`GetServerSock(int ServerCode)` (netplay.cpp:857): for EXTEND, returns `smWsockExtendServer` only if it differs from `smWsockServer`, else returns `smWsockUserServer`. `GetAreaServerSock()` (netplay.cpp:885) returns the right area socket based on `lpCurPlayer->OnStageField`.

---

## Port Numbers (smwsock.h:16-64)

| Language build macro | `TCP_SERVPORT` |
|---|---|
| `_LANGUAGE_KOREAN` (default/test) | 10003 (test: 10009) |
| `_LANGUAGE_CHINESE` | 10004 |
| `_LANGUAGE_TAIWAN` | 10005 |
| `_LANGUAGE_JAPANESE` | 10006 |
| `_LANGUAGE_ENGLISH` (non-Philippines) | 10009 |
| `_LANGUAGE_PHILIPIN` | 10010 |
| `_LANGUAGE_VEITNAM` | 10011 |
| `_LANGUAGE_BRAZIL` | 10012 |
| `_LANGUAGE_ARGENTINA` | 10014 |
| `_LANGUAGE_THAI` | 10008 |

`TCP_GAMEPORT = 8180` (smwsock.h:12) — used for peer-to-peer connections (`ConnectOtherPlayer`).

---

## Connection Lifecycle

### Startup (netplay.cpp:6126-6226)

```
NetWorkPlay() first call (NetWorkInitFlag==0):
  ConnectServer_Main()              netplay.cpp:528
       ├─ smConnectSock(szServIP, port)        → smWsockServer
       ├─ smConnectSock(szDataServIP, port)    → smWsockDataServer (or alias)
       ├─ smConnectSock(szUserServIP, port)    → smWsockUserServer (or alias)
       └─ smConnectSock(szExtendServIP, port)  → smWsockExtendServer (or alias)

  rsMainServer.Init(smWsockServer)             netplay.cpp:6152
  SendPlayDataToServer()                       netplay.cpp:6155
  SendGetRecordData(szName)                    → smWsockDataServer  (netplay.cpp:6168)
  SendCheckIP(code, lpsmSock)                  for each distinct socket (netplay.cpp:6171-6183)
```

### Handshake Sequence (server → client inbound)

| Step | Opcode | Value | Client action |
|---|---|---|---|
| 1 | `smTRANSCODE_VERSION` | 0x4847008A | `CheckServerInfo()`: checks `Client_Version < lpTransCommand->WParam` (fail = SetGameError(1)); also checks integrity constant `(-Client_Version*2) != CLIENT_VERSION_CHECK` |
| 2 | `smTRANSCODE_SERVER_INFO` | 0x484700C0 | Store `sinItemTime` (server time_t), initialize clan server list via `web_DB_ip_port_init()`, call `CheckProcessModule()` |
| 3a | `smTRANSCODE_RECORDDATA` | 0x48470081 | Chunk assembled by `rsRECORD_DBASE::RecvRecordDataFromServer()`, then `ResotrRecordData()` populates `lpCurPlayer->smCharInfo` and inventory |
| 3b | `smTRANSCODE_FAILRECORDDATA` | 0x48470083 | New character — `CheckStartCharInfo()` validates initial stats, triggers game entry |
| 4 | `smTRANSCODE_CONNECTED` | 0x48470080 | Start game clock (`LParam` = server time), send `SendSetObjectSerial_First`, `SendNetworkQuality`, `SendProcessInfo` |

Note: `Server_LimitVersion = 167` (netplay.cpp:175) is defined as a client variable but is **not used** in `CheckServerInfo()`. The actual minimum version is whatever value the server sends in `WParam` of the VERSION packet.

### World clock ownership

The server is authoritative; rendering never starts its own day/night timer.
The shared schedule is declared in `src/game/world/GameTime.h` and included by
`app/playmain.h`: GAME_WORLDTIME_MIN=800 ms per game minute, GAME_HOUR_DAY=4,
GAME_HOUR_GLOW=22, GAME_HOUR_DARKNESS=23 and GAME_HOUR_NIGHT=24 (day length,
not a second night-start threshold).

`rsTRANS_SERVER::RecvMessage` handles the following server-time inputs:

| Message | Field | Client operation |
|---|---|---|
| `smTRANSCODE_CONNECTED` on `smWsockServer` | LParam, server tick milliseconds | `dwGameWorldTime = DWORD(LParam)/800`; rebuild hour/minute; record connected client/server timestamps |
| `smTRANSCODE_CHECK_NETSTATE` reply | SParam, server tick milliseconds | Convert with the same divisor; when absolute drift is greater than ten game minutes, replace dwGameWorldTime and immediately rebuild hour/minute |

These fields are int32 slots in the existing 24-byte smTRANS_COMMAND; timestamp
bits are interpreted through the DWORD conversion. No packet field or unit is
changed by environmental lighting. The server's CONNECTED sender assigns WParam
to the object serial and LParam to its current tick. The CHECK_NETSTATE sender
assigns the current tick to SParam and clears LParam/WParam/EParam in that reply.
Server gameplay computes its hour using GetCurrentTime()-dwOffsetTime; that
inter-server synchronization offset remains server-owned.

Between network updates, the existing WinMain WM_TIMER advances the maintained
client minute once per four 200-ms timer notifications. This timer can drift
when messages are delayed; CHECK_NETSTATE retains its greater-than-ten-minute
correction threshold. This is the existing synchronized client clock, not a
new renderer timer. `UpdateGameClockFromWorldTime` applies the signed int32 debug
offset, positive modulo 1440 and consistent /60 and %60 extraction. The debug
`/time_offset` command uses the same update function.

`GetInterpolatedGameTimeOfDayMinutes` reads the maintained world minute and
adds `min(elapsedSinceMinuteUpdate/800, 0.999)`. The read cannot advance a whole
minute independently, and accepted server corrections reset its timestamp.
WorldPresentation reads it once per world frame for the gradient, solar vector
and shadow eligibility. HoSky's ordinary outdoor RGB/darkness blend samples the
same clock; weather smoothing is a separate presentation weight and cannot
advance time of day. See [environment lighting](../engine/lighting-and-shadows.md#outdoor-time-of-day-and-weather-lighting)
for palette, sky periods, interpolation and fallback contracts.

### Steady-State Loop (netplay.cpp:6228-6461)

| Trigger | Period | Action |
|---|---|---|
| `PlayCounter - Ts_LastSendCounter > PLAYSERVER_SENDCOUNTER` | 70 ticks (~1 sec at 70fps) | `SendPlayDataToServer()` → `rsMainServer.SendPlayData()` → `TRANS_PLAYPOS` to smWsockServer + extend; then `DisconnectFarPlayer()` |
| `lpCurPlayer->PlayBuffCnt & 0x3F == 0` AND `dwPlayTime - dwLastSendPlayTime > 400ms` | ~every 64 animation frames | `lpCurPlayer->MakeTransPlayData()` → `lpsmSock->Send()` to `smWsockUserServer` or area server |
| `PlayCounter & 0x1FF == 0` | 512 ticks | `TransCheckNetwork()` → sends `smTRANSCODE_CHECK_NETSTATE` heartbeat to all connected servers |
| `PlayCounter & 0x1FF == 0x80` | 512 ticks, offset 128 | `SendPlayTimerMax()` → anti-cheat timer report |
| `PlayCounter & 0x1F == 0` | 32 ticks | Stall detection: if server silent >3 seconds, `WaitReadMessage += 24` to force-wake recv thread |
| Area server stall | 32 ticks | Area servers monitored: if silent >2 seconds, `WaitReadMessage += 24` + `smCheckWaitMessage()` (netplay.cpp:6388-6413) |

`NET_SENDING_WAIT_TIME = 400` ms (netplay.cpp:6117), `NET_SENDING_WAIT_TIME2 = 1000` ms.

`NET_LOADING_WAIT_LIMIT = 10000` ms (netplay.cpp:66, comment: "loading wait time 10 seconds").  This is the hard timeout for a field-map load: if `dwLoadingTime` is set and `GetCurrentTime() > dwLoadingTime + 10000`, the client sets `DisconnectFlag = GetCurrentTime()` and clears `dwLoadingTime`, forcing an immediate disconnect rather than waiting indefinitely for the server to respond during loading (`netplay.cpp:6314–6323`).  This constant is only defined in `netplay.cpp` (not in any header) and has a single use site.

### Disconnection

`DisconnectPlayer()` (netplay.cpp:5761) detects which socket dropped (main, data, user, extend, or area[0/1]) and sets `DisconnectFlag = GetCurrentTime()`. The game loop in `playmain.cpp` detects `DisconnectFlag != 0` and triggers reconnect or quit.

`DisconnectServerFull()` (netplay.cpp:619) closes all four server sockets cleanly, null-checking aliases to avoid double-close.

`DIS_TIME_OVER = 30000 ms` (netplay.h:267) — `chrOtherPlayer[]` slots where `dwLastTransTime` is stale by this amount are cleaned up by `DisconnectFarPlayer()`.

Display warning thresholds: `DISPLAY_TRANS_TIME_OVER = 7000 ms`, `DISPLAY_TRANS_TIME_OVER_FAR = 4000 ms` (netplay.h:269-270).

---

## Packet Encryption (smwsock.cpp)

Two XOR encryption schemes are present. The receiver distinguishes them by the high 16 bits of the packet's `code` field (or a secondary key field for encoded packets):

### Static XOR via EncodePacket (used in Send3)

`EncodePacket(DWORD dwKey, DWORD PacketCnt, BYTE *lpPacket, BYTE *lpEncBuff)` — Produces an 8-byte header `[originalSize+8, (key_high<<16)|checksum16, sKey, 0]` prepended to the XOR-encoded body. Key tag is `dwKey | smTRANSCODE_ENCODE_PACKET (0x80010000)`.

Corresponding decode: `DecodePacket(BYTE *lpPacket, BYTE *lpDecBuff)`.

### Static XOR via EncodePacket2 (used in Send2 — always active)

`EncodePacket2(DWORD dwKey, DWORD PacketCnt, BYTE *lpPacket, BYTE *lpEncBuff, BYTE bEncXor)` (smwsock.cpp:2728) — Same structure but uses `bEncXor` as an additional per-byte running XOR. `dwEncPacketCode` (defaults to `smTRANSCODE_ENCODE_PACKET = 0x80010000`) is OR'd into the high word.

Corresponding decode: `DecodePacket2(BYTE *lpPacket, BYTE *lpDecBuff, BYTE bDecXor)`.

Note: In `Send2()`, `fnEncodePacket` is explicitly set to NULL at smwsock.cpp:1605 (`//DRZ_EDIT` comment). This means the dynamic encode function pointer path is **dead code** in Send2. Only `EncodePacket2` is used.

### Dynamic ASM Patch (disabled: `_USE_DYNAMIC_ENCODE` is commented out in NetType.h:21)

The server could push custom encode/decode routines via `smTRANSCODE_DAMAGE_ENCODE_MEM` / `smTRANSCODE_PACKET_DYNFUNC`. These would install x86 machine code blobs through `fnEncodePacket` / `fnDecodePacket` / `fnDecodeDamagePacket` function pointers. When `_USE_DYNAMIC_ENCODE` is not defined, `dm_DecodePacket()` and `dm_EncodePacket()` (static implementations in `src/game/combat/Damage.cpp`) are used instead. `smTRANSCODE_ENCODE_PACKET2 (0x90010000)` signals that `fnDecodePacket` should be used on the receive path (netplay.cpp:1582-1587), but since `fnDecodePacket` is NULL when the dynamic feature is disabled, packets with that tag are silently dropped (return FALSE).

### Replay Protection (netplay.cpp:1594-1604)

On receive of an encrypted packet:
1. `cnt = dwDataKey & 0xFFFF` — extract 16-bit sequence number.
2. `CheckEncRecvPacket(cnt)` scans `EncRecvPackets[0..15]` ring. If duplicate, return FALSE (silently drop).
3. If `cnt < (EncPacketRecvCount - ENC_PACKET_REC_MAX)` — too old, return FALSE.
4. `PushEncRecvPacket(cnt)` records it.

`PUTITEM` and `ADDEXP` are additionally blocked if they arrive **unencrypted** (`src/network/dispatch/netplay.cpp:1535`). `ADDEXP_PARTY` is not in that filter, but the server only sends it encoded.

---

## rsTRANS_SERVER Class (netplay.cpp:1399)

The dispatcher class. One global instance: `rsMainServer` (referenced throughout netplay.cpp, defined as a global at the bottom of the class definition block).

### Members

| Member | Type | Meaning |
|---|---|---|
| `TransBuff[smSOCKBUFF_SIZE]` | `char[8192]` | Scratch buffer for outgoing packet assembly |
| `lpRecorder` | `rsRECORD_DBASE *` | Accumulates incoming RECORDDATA chunks |
| `RecvDataQue[64]` | `smTHREADSOCK *[]` | Deferred-processing queue (RECV_DATA_QUE_COUNT=64 at netplay.cpp:1395) |
| `RecvDataQuePush / RecvDataQuePop` | `int` | Ring indices for deferred queue |
| `TransPlayPosLast` | `TRANS_PLAYPOS` | Previous position sent (dead-reckoning skip: skip if position delta < 16 units) |
| `TransPlayPosCount` | `int` | Counter of position sends |
| `lpsmSock` | `smWINSOCK *` | Main server socket (public) |

### Methods

| Method | Behavior |
|---|---|
| `Init(smWINSOCK *)` | Resets queue indices, initializes critical section (netplay.cpp:4343) |
| `SendChat(char *)` | Assembles and routes chat based on prefix; see Chat System section |
| `SendPlayData(smCHAR *)` | Builds `TRANS_PLAYPOS`, sends to `smWsockServer` + extend + area servers if `AreaServerMode`. Skips if position unchanged by < 16 units |
| `RecvMessage(smTHREADSOCK *)` | The ~3,000-line dispatch switch (netplay.cpp:1482), called under `cSection` critical section |
| `RecvMessageQue()` | Drains `RecvDataQue[]`, called from `PlayRecvMessageQue()` each frame (netplay.cpp:6095) |

---

## Inbound Packet Dispatch (rsTRANS_SERVER::RecvMessage)

Entry point: `netplay.cpp:1482`. Guarded by `cSection` critical section (entered in `RecvPlayData`, netplay.cpp:6041).

**Loading deferral (netplay.cpp:1535-1570)**: When `MessageLoading` is set, movement/attack/item packets (`ATTACKDATA2`, `ATTACKDATA`, `PLAYDATA1-3`, `TRANSPLAYDATA`, `PLAYDATAGROUP`, `PLAYITEM`) are **discarded**. All other packets are queued in `RecvDataQue[]` (heap-allocated `smTHREADSOCK` copy) for later replay via `RecvMessageQue()`.

**Encryption dispatch (netplay.cpp:1572-1615)**: High 16 bits of `IPData[1]` are checked against `smTRANSCODE_ENCODE_PACKET (0x80010000)` and `smTRANSCODE_ENCODE_PACKET2 (0x90010000)`. If encrypted, decode into a stack-local `smEncData` buffer. For `ENCODE_PACKET2`, requires `fnDecodePacket != NULL` (will silently return FALSE if NULL). A heap copy of `lpCurPlayer->smCharInfo` is made before processing so the anti-cheat can detect mutations (`lpCharInfo_MsgBack`, freed at end).

### Important Opcode Handlers

| Opcode | Value | Handler Summary |
|---|---|---|
| `smTRANSCODE_CHATMESSAGE` | 0x48471001 | Appends to `ChatBuff[]` ring buffer |
| `smTRANSCODE_PLAYERINFO` | 0x48470020 | Full player info: `FindAutoPlayer(dwObjectSerial)` → `lpChar->RecvPlayData(pData)` |
| `smTRANSCODE_PLAYERINFO_Q` | 0x4847004C | Quick (partial, `smCHAR_INFO_QUICK_SIZE=192` bytes) player info variant |
| `smTRANSCODE_PLAYDATAGROUP` | 0x48470014 | Batch of `smPLAYDATA` entries; iterates, finds/creates `chrOtherPlayer` slots |
| `smTRANSCODE_PLAYDATA1/2/3` | 0x48470010-12 | Single player movement update → `lpChar->RecvPlayData(pData)` |
| `smTRANSCODE_TRANSPLAYDATA` | 0x48470013 | Transition play data variant → same handler |
| `smTRANSCODE_ATTACKDATA2` | 0x50322040 | Encrypted attack; decoded via `dm_DecodePacket()` (or `fnDecodeDamagePacket` if `_USE_DYNAMIC_ENCODE`), checksum verified via `dm_GetDamgeChkSum_S2V()`, falls through to ATTACKDATA handler |
| `smTRANSCODE_ATTACKDATA` | 0x48470030 | Attack: calls `CheckInvenItemToServer()`, `Record_RecvDamage()`; falls through to PLAYDATA handler |
| `smTRANSCODE_PLAYITEM` | 0x48470050 | Ground item list; populates `scItems[]` display array |
| `smTRANSCODE_DELITEM` | 0x48470051 | Removes item from `scItems[]` |
| `smTRANSCODE_PUTITEM` | 0x48470052 | Server grants item; validates checksum, adds to inventory or money (must be encrypted) |
| `smTRANSCODE_GETITEM` | 0x4847005A | Confirms pending item pickup; same logic as PUTITEM |
| `smTRANSCODE_CONNECTED` | 0x48470080 | Connection confirmed; sets game clock from `LParam`, sends ObjectSerial |
| `smTRANSCODE_RECORDDATA` | 0x48470081 | Character data chunk; assembled by `rsRECORD_DBASE::RecvRecordDataFromServer()` |
| `smTRANSCODE_FAILRECORDDATA` | 0x48470083 | No saved data (new char); triggers immediate play entry |
| `smTRANSCODE_RECORDRESULT` | 0x48470084 | Save confirmation from server |
| `smTRANSCODE_VERSION` | 0x4847008A | Version check; calls `CheckServerInfo()` |
| `smTRANSCODE_CHECK_NETSTATE` | 0x4847008B | Heartbeat from main server; updates `dwMainServ_RecvTime` |
| `smTRANSCODE_CHECK_NETSTATE2..5` | various | Per-connection heartbeats for data/user/extend/area servers |
| `smTRANSCODE_SERVER_INFO` | 0x484700C0 | Server time, clan server list, area server URLs |
| `smTRANSCODE_ADDEXP` | 0x48470031 | EXP grant (must be encrypted); 40-byte `TRANS_ADD_EXP`; validates length, `RecvExp`, and `Protect == GetAddExpProtectCode(Exp, dwObjectSerial)` |
| `smTRANSCODE_ADDEXP_PARTY` | 0x48470029 | Party EXP grant; same struct, checksum and handler (no `CheckChangeJob3QuestItem()` call) |
| `smTRANSCODE_WARPFIELD` | 0x48470040 | Teleport player to coordinates + field index |
| `smTRANSCODE_TRADEITEMS` | 0x48470041 | Trade window contents from remote player |
| `smTRANSCODE_TRADE_REQUST` | 0x48470042 | Trade request; LParam: 0=request, 1=server-confirm, 2=open window, 3=cancel |
| `smTRANSCODE_TRADE_ITEMKEY` | 0x48470043 | Trade success key exchange |
| `smTRANSCODE_TRADE_READYITEM` | 0x48470044 | Both sides confirmed trade; executes item/money transfer |
| `smTRANSCODE_WAREHOUSE` | 0x48470047 | Warehouse contents received; calls `LoadWareHouse()` |
| `smTRANSCODE_OPEN_WAREHOUSE` | 0x48470048 | NPC opened warehouse; relays request to data server |
| `smTRANSCODE_PARTY_UPDATE` | 0x484700A0 | Full party member list |
| `smTRANSCODE_PARTY_PLAYUPDATE` | 0x484700A3 | Party HP/position ticks; forwarded to other connected servers |
| `smTRANSCODE_PARTY_RELEASE` | 0x484700A4 | Party dissolved; forwarded to all servers |
| `smTRANSCODE_PLAYERKILLING` | 0x48470059 | PK death notification; calls `DeadPlayerExp()` |
| `smTRANSCODE_DEAD_PLAYER` | 0x50320E00 | Server-authoritative death; forces dead animation and triggers EXP loss |
| `smTRANSCODE_CRAFTITEM` | 0x50320200 | Item crafting result |
| `smTRANSCODE_AGINGITEM` | 0x50320202 | Item aging result |
| `smTRANSCODE_AGING_UPGRADE` | 0x50320204 | Aging upgrade success; calls `SendCommandUser(smCOMMNAD_USER_AGINGUP)` |
| `smTRANSCODE_SHOPTITEM` | 0x50320210 | Buy from NPC shop confirmed |
| `smTRANSCODE_SHOP_SELLITEM` | 0x50320212 | Sell to NPC shop confirmed; adds money |
| `smTRANSCODE_CHECKITEM` | 0x50320300 | Item checksum verification result |
| `smTRANSCODE_ERRORITEM` | 0x50320310 | Item invalid; triggers error handling |
| `smTRANSCODE_CLEARPOTION` | 0x50320320 | Resets potion state |
| `smTRANSCODE_PROCESS_SKILL` | 0x50320A20 | Skill activation; calls `RecvProcessSkill()` |
| `smTRANSCODE_CANCEL_SKILL` | 0x50320A10 | Cancel summon skill |
| `smTRANSCODE_PARTY_SKILL` | 0x50320A00 | Party-wide skill effect |
| `smTRANSCODE_VIRTURAL_POTION` | 0x50320B00 | Auto-potion trigger (life/mana/stamina); stored in `lpTransVirtualPotion` |
| `smTRANSCODE_CLAN_SERVICE` | 0x50320C00 | Clan join/leave service; calls `RecvClanJoinService()` |
| `smTRANSCODE_BLESSCASTLE_INFO` | 0x503220C0 | Bless Castle siege state update |
| `smTRANSCODE_COMMAND_USER` | 0x4847005C | Nearby character event code; calls `RecvCommandUser()` |
| `smTRANSCODE_AREA_SERVER_MAP` | 0x50324000 | Area server zone assignment; calls `RecvAreaServerMap()` (AreaServer.cpp:301) |
| `smTRANSCODE_CLOSECLIENT` | 0x484700E6 | Server orders client to disconnect |
| `smTRANSCODE_MESSAGEBOX` | 0x48478100 | Server pop-up message |
| `smTRANSCODE_ITEM_EXPRESS` | 0x48478A80 | Item postal delivery |
| `smTRANSCODE_SEND_DATASERVER` | 0x50320100 | Server relay: re-send enclosed packet to data server |
| `smTRANSCODE_SEND_GAMESERVER` | 0x50320110 | Server relay: re-send to all game servers |
| `smTRANSCODE_SEND_AREASERVER` | 0x50320120 | Server relay: re-send to area server |
| `smTRANSCODE_SEND_AGAME_SERVER` | 0x50320130 | Relay to area + main server; also updates premium item timers |
| `smTRANSCODE_NPROTECT` | 0x50320700 | nProtect anti-cheat command (WParam=100 = remove) |
| `smTRANSCODE_GAMEGUARD_AUTH` | 0x50320710 | GameGuard challenge-response |
| `smTRANSCODE_FUNCTION_MEM` | 0x50320420 | Memory integrity check request; handled by `RecvMemFuncData()` |
| `smTRANSCODE_FUNCTION_MEM2` | 0x48478300 | Memory integrity check result 2; may execute embedded code via `fnChkMem2` pointer |
| `smTRANSCODE_DAMAGE_ENCODE_MEM` | 0x50322F00 | Dynamic damage packet encoder install (inactive without `_USE_DYNAMIC_ENCODE`) |
| `smTRANSCODE_PACKET_DYNFUNC` | 0x50323000 | Dynamic packet encode function install (inactive without `_USE_DYNAMIC_ENCODE`) |
| `smTRANSCODE_HACKTRAP` | 0x50320A90 | Hack detection trap packet |
| `smTRANSCODE_FINDCRACK` | 0x48470036 | Anti-cheat crack check request; calls `CheckCracker()` |
| `smTRANSCODE_SMELTINGITEM` | 0x50325001 | Smelting result |
| `smTRANSCODE_MANUFACTURE` | 0x50326001 | Manufacturing result |
| `smTRANSCODE_MIXTURE_RESET_ITEM` | 0x50326006 | Mixture reset result |
| `smTRANSCODE_SOD_RESULT` | 0x50320900 | Seal of Dimension ranking |
| `smTRANSCODE_COUPLERING` | 0x48471006 | Couple ring deletion |
| `smTRANSCODE_XIGNCODE_PACKET` | 0x48470400 | XignCode anti-cheat data (conditional on `_XIGNCODE_CLIENT`) |
| `smTRANSCODE_XTRAP_PACKET` | 0x48470300 | XTrap anti-cheat data (conditional on `_xTrap_GUARD`/`_XTRAP_GUARD_4_`) |
| `smTRANSCODE_PLAYLIST` | (unknown) | **Fully commented out** (netplay.cpp:1643-1684); direct peer-to-peer IP list handler is dead code |

---

## Key Send Helpers

All send helpers declared in `netplay.h`. Convention: `Send*` or `SendXxx*`. Sensitive data (items, EXP, attack) uses `smWsockDataServer->Send2(...)` (encrypted). Game-state data uses `smWsockServer->Send(...)` (plaintext).

### Movement / Presence

| Function | Destination | Packet |
|---|---|---|
| `SendPlayDataToServer()` → `rsMainServer.SendPlayData()` | `smWsockServer` + extend (+ area if `AreaServerMode`) | `TRANS_PLAYPOS` (`smTRANSCODE_POSITION`) |
| `lpCurPlayer->MakeTransPlayData()` → `lpsmSock->Send()` | `smWsockUserServer` or area server | `smTRANS_PLAYDATA` (`smTRANSCODE_PLAYDATA1/2/3/TRANS`) |

### Attack

| Function | Destination | Packet |
|---|---|---|
| `QuickSendTransAttack(lpChar, power, AttackState, Resistance)` | area server sock | `TRANS_ATTACKDATA2` (`smTRANSCODE_ATTACKDATA2`) |
| `Skil_RangeAttack(x,y,z,range,power,TargetState)` | area server sock | `TRANS_SKIL_ATTACKDATA` |
| `SendFalconDamage/SendDancingSwordDamage/SendMuspellDamage/...` | area server | `TRANS_SKIL_ATTACKDATA` variants |

### Character / Data Save

| Function | Destination | Packet |
|---|---|---|
| `SaveGameData()` (via `rsRecorder`) | `smWsockDataServer` | `TRANS_RECORD_DATAS` via `rsRECORD_DBASE` |
| `SendGetRecordData(szName)` | `smWsockDataServer` | `smTRANSCODE_GETRECORDDATA` |

### Item

| Function | Destination | Packet |
|---|---|---|
| `SendSaveThrowItem(lpItemInfo)` | `smWsockDataServer` | `smTRANSCODE_SAVETHROWITEM` |
| `SendSaveThrowItem2(lpItemInfo)` | `smWsockDataServer` | `smTRANSCODE_SAVETHROWITEM2` |
| `SellItemToServer(lpItem, Count)` | `smWsockDataServer` | `smTRANSCODE_SHOP_SELLITEM` |
| `SendCheckItemToServer(lpItem)` | `smWsockDataServer` | `smTRANSCODE_CHECKITEM` |
| `SendCraftItemToServer(lpsCraftItem)` | `smWsockDataServer` | `smTRANSCODE_CRAFTITEM` |
| `SendAgingItemToServer(lpsCraftItem)` | `smWsockDataServer` | `smTRANSCODE_AGINGITEM` |
| `SendWingItemToServer(lpsCraftItem)` | `smWsockDataServer` | `smTRANSCODE_WINGITEM` |
| `SendSmeltingItemToServer(ptr)` | `smWsockDataServer` | `smTRANSCODE_SMELTINGITEM` |
| `SendManufactureItemToServer(ptr)` | `smWsockDataServer` | `smTRANSCODE_MANUFACTURE` |

### Social / Misc

| Function | Destination | Packet |
|---|---|---|
| `SendChatMessageToServer(szMessage)` | `smWsockUserServer` or area server | `smTRANSCODE_CHATMESSAGE` |
| `SendJoinPartyUser(dwObjectCode)` | `smWsockServer` | `smTRANSCODE_PARTY_JOIN` |
| `SendRequestTrade(dwObjSerial, Flag)` | `smWsockServer` | `smTRANSCODE_TRADE_REQUST` |
| `SendTradeItem(dwSender)` | `smWsockServer` | `smTRANSCODE_TRADEITEMS` |
| `PlayerKilling(dwObjectSerial)` | `smWsockServer` | `smTRANSCODE_PLAYERKILLING` |
| `SendClanJoinService(dwMsgCode, lpChar)` | `smWsockServer` | `smTRANSCODE_CLAN_SERVICE` |

### Admin / Anti-cheat

| Function | Destination | Packet |
|---|---|---|
| `SendSetHackUser(StopGame)` | `smWsockDataServer` | internal hack report |
| `SendSetHackUser2(Type, LParam)` | `smWsockDataServer` | internal hack report |
| `SendSetHackUser3(Type, LParam, SParam)` | `smWsockDataServer` | internal hack report |
| `SendAdminMode(AdminNum)` | `smWsockServer` | `smTRANSCODE_ADMINMODE` |
| `CheckCracker(lpTransFindCrack)` | calls `src/client/cracker.cpp` | validates anti-tamper window checksum |

---

## Chat System

The client maintains a ring buffer `ChatBuff[CHATBUFF_MAX=64]` of `CHATBUFF` entries (message + sender IP/flag, netplay.cpp:204-214). A second set `ChatBuff2[6][64]` is used for filter-mode display (6 filter channels).

`dwIP` field in `CHATBUFF` is overloaded as a color/type tag:
- `dwMyIP` (own IP) → orange `RGB(255,128,96)`
- 0 = system/self message → orange
- 1 = whisper received → blue `RGB(150,190,255)`
- 2 = whisper sent → blue
- 3 = announcement/notice → purple `RGB(230,160,255)`
- 4 = party chat → green `RGB(200,255,0)`
- 5 = clan chat → yellow `RGB(255,255,80)`
- 6 = trade message → cyan `RGB(200,255,255)`

Chat rate limiting (`SendChatMessageToServer`, netplay.cpp:4645): enforces 2-second minimum between messages and blocks repeated identical text within 5 seconds. After 10 messages in 2 seconds, chat is silenced until the cooldown expires.

Chat prefixes (parsed in `rsMainServer.SendChat`):
- No prefix → normal chat; sent to `smWsockUserServer` or area server
- `@` → party chat (`smTRANSCODE_PARTY_CHATMSG`)
- `/` → command/whisper → `smWsockServer`
- `//` → whisper → `smWsockUserServer`
- `~` → broadcast to all servers simultaneously
- `` ` `` → data server only

---

## Anti-Cheat Mechanisms

### 1. EXP Checksum (`src/network/dispatch/netplay.cpp:2518-2547`)

`ADDEXP` and `ADDEXP_PARTY` carry a 40-byte `TRANS_ADD_EXP` (`size`, `code`, `DWORD dwObjectSerial`, `int Reserved`, `std::int64_t Exp`, `std::int64_t Protect`, `std::int64_t ExpOutCode`). The handler:

1. ignores the packet if the decoded length `IPData[0] < sizeof(TRANS_ADD_EXP)`;
2. looks up the monster with `FindAutoPlayer(dwObjectSerial)` and ignores the award if the monster is unknown or its `smCHAR::RecvExp` (`std::int64_t`) is already non-zero;
3. accepts only if `Protect == GetAddExpProtectCode(Exp, dwObjectSerial)` (`(uint64(Exp)*3 + uint64(dwObjectSerial)*13)*2002` modulo 2^64). Failure triggers `SendSetHackUser2(1800, low 32 bits of Exp)`;
4. on success calls `CheckServerExp()` (per-connection `sSERVER_EXP`: `InputExp += Exp`, `Counter++`, `Total1 = Protect`, `Total2 = ExpOutCode`, all `std::int64_t`; `SendSetHackUser(83)` if `(Total1 ^ Total2) + 1600000 < InputExp`), then `AddExp(Exp)`, `RecvExp += Exp`, and sets the 64-bit `addExp`; `ADDEXP` (not `ADDEXP_PARTY`) also calls `CheckChangeJob3QuestItem()`.

At the end of `RecvMessage()` the EXP gain is re-checked against the `lpCharInfo_MsgBack` backup: `gainedExp = int64(GetXorExp64(current) - GetXorExp64(backup))`. If `gainedExp > addExp`, the backup is restored, `SaveGameData()` runs, and the stored `Exp` word is incremented without `ReformCharForm()`, so the next `CheckCharForm()` fails → `SendSetHackUser(81)` → `DisconnectServerCode = 4`. Because the comparison is 64-bit, legitimate awards above `INT_MAX` do not trip it.

### 2. Item Integrity

`TRANS_ITEMINFO` items arriving via `PUTITEM`/`GETITEM` must pass `CheckItemForm()`. Gold items go through `CheckServerMoney()` which accumulates and cross-checks total input money vs. a server-provided XOR'd limit.

### 3. Attack Checksum (netplay.cpp:1899-1906)

`TRANS_ATTACKDATA2` is decoded with `dm_DecodePacket()`, then `dm_GetDamgeChkSum_S2V()` must match `dwDamageChkSum`. Failure triggers `SendSetHackUser3(8580, Power, (DWORD)dm_DecodePacket)`.

### 4. Memory Integrity

Server can request memory checksum scans via `smTRANSCODE_FUNCTION_MEM`/`smTRANSCODE_FUNCTION_MEM2`. Response computed by `funcCheckMemSum(FuncPoint, count)` (netplay.h:329) and sent back.

### 5. Version Check (netplay.cpp:485-505)

`CheckServerInfo()` verifies:
- `(-Client_Version*2) == CLIENT_VERSION_CHECK` — integrity: ensures `Client_Version` constant has not been patched at runtime. `CLIENT_VERSION_CHECK = -CLIENT_VERSION_NUM*2` (netplay.cpp:172).
- `Client_Version >= lpTransCommand->WParam` — minimum version required by server is in `WParam` of the VERSION packet. `Client_Version` is set at compile time (`CLIENT_VERSION_NUM`, e.g., 3000 for Korean). `Server_LimitVersion (167)` at netplay.cpp:175 is defined but **never used** in CheckServerInfo.

### 6. New-Character Validation (netplay.cpp:967)

`CheckStartCharInfo()` verifies a new character has Level < 2, stats ≤ 102, and zero EXP/money/ChangeJob.

### 7. EncodeParam (netplay.cpp:8531)

```cpp
DWORD EncodeParam( DWORD Param )
{
    return (Param + (Param<<4)) * 2002;   // == Param * 17 * 2002
}
```

Used to obfuscate parameter values in outgoing packets (e.g., skill packets at netplay.cpp:8034, 8057).

### 8. nProtect / GameGuard / XTrap / XignCode

Conditional compilation for multiple anti-cheat SDKs; opcodes 0x50320700, 0x50320710, 0x48470300, 0x48470400.

---

## rsPLAYINFO Class (smPacket.h:1094)

Per-player session state class. On the **server** side, an instance per connected player. On the **client** side, `lpCurPlayer` is an `smCHAR` that mirrors the most important fields.

Key fields (smPacket.h:1094-1213):

| Field | Type | Meaning |
|---|---|---|
| `smCharInfo` | `smCHAR_INFO` | Full character stats/info struct |
| `srPlayBuff[srPLAYBUFF_MAX+1][TRANS_BUFF_SIZE]` | `char[5][4096]` | Circular animation keyframe buffers (5 slots × 4096 bytes) |
| `ThrowItemInfo[THROW_ITEM_INFO_MAX=64]` | `sTHROW_ITEM_INFO[64]` | Server-acknowledged dropped item tracking (code/key/checksum) |
| `InvenItemInfo[INVEN_ITEM_INFO_MAX+16]` | `sTHROW_ITEM_INFO[316]` | Inventory item server-side checksums (300+16) |
| `WareHouseItemInfo[120]` | `sTHROW_ITEM_INFO[120]` | Warehouse item checksums |
| `dwDecPacketCode` | `DWORD` | Current packet decode key |
| `bPacketXor[2]` | `BYTE[2]` | Packet XOR decode bytes |
| `lpsmSock` | `smWINSOCK *` | Socket for this player's data (server-side) |
| `dwObjectSerial` | `DWORD` | Unique object ID assigned by server |
| `sMyShopList[MYSHOP_LIST_MAX=32]` | `sMYSHOP_SELL_INFO[32]` | Personal shop listing |

---

## smReg (src/platform/settings/smReg.cpp, src/platform/settings/smreg.h)

Provides three exported functions (smreg.h:2-4):

```cpp
char *GetRegString( HKEY hkeyRoot, char *RegPath, char *RegName );
int   SetRegString( HKEY hkeyRoot, char *RegPath, char *RegName, char *data );
int   DeleteRegValue( HKEY hkeyRoot, char *RegPath, char *RegName );
```

When `FILE_REG_NAME = "ptReg.rgx"` is defined (all builds except Vietnam and Argentina), these first check/write a local text file `ptReg.rgx` in key-value pairs (`"key" "value"\r\n` format, smReg.cpp:121). On cache miss, fall back to the Windows Registry (`RegOpenKey`/`RegQueryValueEx`). On registry success, the value is written back to the file for future fast lookups.

Vietnam (`_LANGUAGE_VEITNAM`) and Argentina (`_LANGUAGE_ARGENTINA`) builds disable `FILE_REG_NAME` (smReg.cpp:9-15) and use only the Windows Registry.

`GetRegDword()`/`SetRegDword()` do **not** exist. Callers that need DWORD values convert via `atoi(GetRegString(...))`.

---

## Key Data Structures

### Packet Header (all packets)
```cpp
int size;  // total packet size in bytes (including these 8 bytes)
int code;  // smTRANSCODE_* opcode
```

### smTRANS_COMMAND (smPacket.h:983)
Generic 4-parameter command packet used for many opcodes:
```cpp
struct smTRANS_COMMAND {
    int size, code;
    int LParam, WParam, SParam, EParam;
};
```

### TRANS_PLAYPOS (smPacket.h:778)
Position update (client → server, every `PLAYSERVER_SENDCOUNTER = 70` ticks):
```cpp
struct TRANS_PLAYPOS {
    int size, code;      // code = smTRANSCODE_POSITION
    rsPLAYPOS rsPlayPos; // DWORD Area (low=world, high=area field code), int x, y, z
    short Hp[2];         // [0]=current HP [1]=max HP
};
```

### TRANS_ATTACKDATA / TRANS_ATTACKDATA2 (smPacket.h:790-827)

```cpp
// TRANS_ATTACKDATA (legacy, smTRANSCODE_ATTACKDATA)
struct TRANS_ATTACKDATA {
    int size, code;
    DWORD dwDestObjectSerial; // attacker
    DWORD dwTarObjectSerial;  // target
    int x, y, z;
    int AttackState, AttackSize, Power;
    DWORD dwChkSum;
    short sRating[2];         // [0]=defense rating [1]=accuracy
    DWORD dwDamageChkSum;
};

// TRANS_ATTACKDATA2 (current, smTRANSCODE_ATTACKDATA2)
struct TRANS_ATTACKDATA2 {
    int size, code;
    DWORD dwChkSum;
    DWORD dwDestObjectSerial, dwTarObjectSerial;
    int x, y, z;
    int AttackState, AttackSize;
    short Power[2], Power2[2], Critical[2];
    int SkillCode;
    DWORD dwTime;
    int AttackCount;
    short MotionCount[2];
    DWORD dwWeaponCode;
    short Area[2];
    int Temp[4];
};
```

### TRANS_SKIL_ATTACKDATA (smPacket.h:833)
Multi-target skill attack (max `SKIL_ATTACK_CHAR_MAX = 42` targets):
```cpp
struct TRANS_SKIL_ATTACKDATA {
    int size, code;
    DWORD dwDestObjectSerial;
    int x, y, z, AttackState, AttackSize, Power;
    DWORD dwChkSum;
    int TargetCount;
    DWORD dwTarObjectSerial[42];
};
```

### smCHAR_INFO (smPacket.h:644)
Full character stats structure. Fields (in order):

| Field | Type | Meaning |
|---|---|---|
| `szName[32]` | `char[]` | Character name |
| `szModelName[64]` | `char[]` | Primary model name |
| `szModelName2[60]` | `char[]` | Secondary model name (reduced from 64 to avoid struct size issues) |
| `ModelNameCode2` | `DWORD` | Secondary model code |
| `dwObjectSerial` | `DWORD` | Server-assigned unique object ID |
| `ClassClan` | `int` | Class/clan affiliation |
| `State` | `int` | Object type flag (NPC/ENEMY/USER) |
| `SizeLevel` | `int` | Model size (0=small to 3=large) |
| `dwCharSoundCode` | `DWORD` | Character sound code |
| `JOB_CODE` | `DWORD` | Job class code |
| `Level` | `int` | Current level |
| `Strength, Spirit, Talent, Dexterity, Health` | `int` | Base stat points |
| `Accuracy, Attack_Rating` | `int` | Combat accuracy values |
| `Attack_Damage[2]` | `int[2]` | Min/max attack damage |
| `Attack_Speed, Shooting_Range, Critical_Hit` | `int` | Attack speed, range, crit chance |
| `Defence, Chance_Block, Absorption` | `int` | Defensive stats |
| `Move_Speed, Sight` | `int` | Movement speed and sight range |
| `Weight[2]` | `short[2]` | Weight capacity |
| `Resistance[8]` | `short[8]` | Elemental damage resistances |
| `Attack_Resistance[8]` | `short[8]` | Elemental attack resistances |
| `Life[2], Mana[2], Stamina[2]` | `short[2]` each | [0]=current [1]=max for each pool |
| `Life_Regen, Mana_Regen, Stamina_Regen` | `float` | Regeneration rates |
| `Exp, Next_Exp` | `int` | Current and next-level EXP thresholds |
| `Money` | `int` | Current gold amount |
| `lpMonInfo` | `smCHAR_MONSTER_INFO *` | Pointer to monster info (null for players) |
| `Brood` | `DWORD` | Faction/group |
| `StatePoint` | `int` | Available stat points |
| `bUpdateInfo[4]` | `BYTE[4]` | Update counters |
| `ArrowPosi[2]` | `short[2]` | Inventory arrow slot positions |
| `Potion_Space` | `int` | Potion inventory slots |
| `LifeFunction, ManaFunction, StaminaFunction` | `int` | HP/MP/SP bonus functions |
| `DamageFunction[2]` | `short[2]` | Damage multiplier functions |
| `RefomCode` | `DWORD` | Reform/reforge code |
| `ChangeJob` | `DWORD` | Job change flags |
| `JobBitMask` | `DWORD` | Available jobs bitmask |
| `wPlayerKilling[2]` | `WORD[2]` | PK counters |
| `wPlayClass[2]` | `WORD[2]` | Play class (two fields for dual-class) |
| `Exp_High` | `int` | High 4 bytes of EXP (64-bit split) |
| `dwEventTime_T` | `DWORD` | Event timer (unix time_t) |
| `sEventParam[2]` | `short[2]` | [0]=event code [1]=event param |
| `sPresentItem[2]` | `short[2]` | Gift item presence flags |
| `GravityScroolCheck[2]` | `short[2]` | Gravity scroll check |
| `dwTemp[11]` | `DWORD[11]` | Reserved (reduced from 12 for gravity scroll) |
| `dwLoginServerIP` | `DWORD` | Login server IP |
| `dwLoginServerSafeKey` | `DWORD` | Login server safety key |
| `wVersion[2]` | `WORD[2]` | Structure version |

Two partial sizes for network optimization (smPacket.h:752-753):
- `smCHAR_INFO_QUICK_SIZE = 192` — bytes sent in a "quick" update (`PLAYERINFO_Q`)
- `smCHAR_INFO_QUICK_SIZE2 = 352` — bytes sent in a "medium" update

---

## Control Flow: Loading a Character

```
NetWorkPlay() first call
  ConnectServer_Main()                    → 4 sockets connected (netplay.cpp:528)
  rsMainServer.Init(smWsockServer)        (netplay.cpp:6152)
  SendPlayDataToServer()                  → position sent
  SendGetRecordData(szName)               → smTRANSCODE_GETRECORDDATA to data server

[Inbound thread]
  smTRANSCODE_VERSION (0x4847008A)        → CheckServerInfo(): check Client_Version >= server's min
  smTRANSCODE_SERVER_INFO (0x484700C0)    → store server time, get clan/area IPs
  smTRANSCODE_RECORDDATA (0x48470081)     → rsRECORD_DBASE::RecvRecordDataFromServer()
    (when all chunks received)
      → ResotrRecordData()                → populate smCharInfo, inventory, warehouse
      → lpCurPlayer->SendCharInfo(smWsockServer)  ← send full char info to game server
  smTRANSCODE_CONNECTED (0x48470080)      → start game clock, SendSetObjectSerial_First,
                                            SendNetworkQuality, SendProcessInfo

For a NEW character (no saved data):
  smTRANSCODE_FAILRECORDDATA (0x48470083) → CheckStartCharInfo()
                                          → lpCurPlayer->SendCharInfo(smWsockServer)
```

---

## Area Server Architecture (src/network/transport/AreaServer.cpp)

When `smTRANSCODE_AREA_SERVER_MAP (0x50324000)` is received, `RecvAreaServerMap()` is called:

1. Stores the `TRANS_SEVER_MAP` (containing IP array indexed by field code) into `TransAreaServer`.
2. Sets `AreaServerMode = TRUE`.
3. Spawns `AreaServer_ControlThread` (one-time) if not already running.

**`AreaServer_ControlThread`** (AreaServer.cpp:65) runs in background, waking every 1 second:

1. Identifies the current field's area server IP via `TransAreaServer.dwIP[StgField[MainStageNum]->FieldCode]`.
2. Checks if `lpWSockServer_Area[0/1]` already holds a connection to that IP.
3. If not connected: calls `smConnectSock3(szIP, TCP_SERVPORT)` to create a new connection.
4. On success: calls `AreaSetObjectSerial(lpWSockServer_AreaTemp)` — sends `smTRANSCODE_PLAYERINFO2` with full `smCHAR_INFO` via `Send3()`.
5. Installs the new socket into `lpWSockServer_Area[MainStageNum]`, possibly displacing the old one.
6. Updates `lpWSockServer_DispArea[0/1]` — if both zones share the same IP, both DispArea pointers point to the same socket.
7. Stale connections (IP not matching either current or background zone) are closed.

`lpWSockServer_Area[]` = raw connections; `lpWSockServer_DispArea[]` = routing view used by packet senders. `GetAreaServerSock()` uses `lpWSockServer_DispArea[lpCurPlayer->OnStageField]`.

Area server recv monitoring (netplay.cpp:6387-6413): stall detection checks every 32 ticks, if an area socket has not received in >2 seconds, `WaitReadMessage += 24` + `smCheckWaitMessage()`.

---

## Other Player (Peer) Connections

The original design supported direct client-to-client TCP connections on `TCP_GAMEPORT=8180`. In PTClassic-master:

- `smTRANSCODE_PLAYLIST` handler (netplay.cpp:1642-1684) is **entirely commented out** — IP list never drives direct connects.
- The `RecvPlayData()` code path that routed peer-socket data to `lpPlayer->RecvPlayData()` is also **commented out** (netplay.cpp:6079-6086); all packets go to `rsMainServer.RecvMessage()`.
- `ConnectOtherPlayer()` (netplay.cpp:5929) and `CreateConnectThread()` (netplay.cpp:5966) still exist and compile, but are never called.
- `chrOtherPlayer[]` slots are populated exclusively from server-relayed data (`PLAYDATAGROUP`, `PLAYERINFO`).
- `ConnectPlayer()`/`DisconnectPlayer()` (netplay.cpp:5722/5761) still handle per-player socket events, primarily for disconnect cleanup.

**Conclusion**: Direct peer-to-peer connections are fully dead code in this codebase.

---

## Non-obvious Conventions and Gotchas

1. **All four server pointers may alias the same `smWINSOCK`**. Code routing to multiple servers must check for equality before sending to avoid duplicate packets (e.g., `if (smWsockExtendServer && smWsockExtendServer != smWsockServer)`). `DisconnectServerFull()` (netplay.cpp:619) handles this correctly.

2. **`Send()` vs. `Send2()` for security-sensitive data**. `Send()` sends plaintext; `Send2()` encrypts. `PUTITEM` and `ADDEXP` are rejected if they arrive unencrypted (`netplay.cpp:1535`). All item- and EXP-related sends must use `Send2`.

3. **`Send3()` is distinct from `Send2()`**: uses `EncodePacket()` (not `EncodePacket2()`). Used specifically by `AreaSetObjectSerial()` to send player info to a newly-connected area server.

4. **`Send2()` dynamic path is hardcoded dead**: `fnEncodePacket = NULL` is set unconditionally at smwsock.cpp:1605. Even if the server pushes a dynamic encoder via `smTRANSCODE_PACKET_DYNFUNC`, it would not be used in Send2.

5. **The `PUTITEM`/`GETITEM` two-step**: Server sends `PUTITEM` with item data → client validates → client sends `GETITEM` back via `smWsockDataServer->Send2()` with checksum → server sends second `GETITEM` to confirm. Prevents item duplication.

6. **Party play update forwarding**: When `PARTY_PLAYUPDATE` or `PARTY_RELEASE` arrives with the client's own `dwObjectSerial` as the first entry, it re-sends to all other connected servers (netplay.cpp:3118-3149). Propagates party state across the multi-server topology.

7. **`cSection` critical section**: `extern CRITICAL_SECTION cSection` (from playmain.cpp) wraps the entire `RecvPlayData()` / `RecvMessage()` call (netplay.cpp:6041/6089). All inbound processing is serialized against the render/game loop.

8. **`MessageLoading` flag**: While a field map is loading, most packets are queued in `RecvDataQue[64]` (heap-allocated copies). Movement, attack, and item-on-ground packets are discarded (netplay.cpp:1535-1570).

9. **`WarningHack` global** (netplay.cpp:228): Set to `TRUE` by any anti-cheat detection. Prevents `ThrowPutItem()` and other mutating actions from executing.

10. **Trade money obfuscation**: Money values in trade structs have 193 added as a trivial obfuscation: `sTrade.Money - 193`, `sTradeRecv.Money - 193` (netplay.cpp:2870-2871). Set with `+193` on the send side (netplay.cpp:8002).

11. **Replay detection window**: Only the last `ENC_PACKET_REC_MAX=16` encrypted sequence numbers are tracked. Packets with sequence number more than 16 below the current max are also rejected (netplay.cpp:1601: `cnt < EncPacketRecvCount - ENC_PACKET_REC_MAX`).

12. **`dwDataKey` lower 16 bits** hold the packet sequence number extracted from the encoded packet's key field (netplay.cpp:1594: `cnt = dwDataKey & 0xFFFF`).

13. **Area server uses `smConnectSock3()`** not `smConnectSock()`. `smConnectSock3()` iterates `smWSock[]` from `CONNECTMAX-1` downward (high indices first), checking both `sock==0` and absence of thread routes in `smTransThreadMode`. Main servers use `smConnectSock()` which iterates forward from index 0.

14. **`PLAYSERVER_SENDCOUNTER = 70*1`** (character.h:39): "70 ticks per second" — this is the game's frame rate assumption, so position is sent roughly once per second. The actual trigger is counter-based, not time-based.

15. **Animation send trigger**: NOT "every 64 ticks of `PlayCounter`". The actual trigger is `lpCurPlayer->PlayBuffCnt & 0x3F == 0` (i.e., the character's animation buffer counter) AND `dwPlayTime - dwLastSendPlayTime > NET_SENDING_WAIT_TIME (400ms)` (netplay.cpp:6271-6272). `PlayBuffCnt` is the character's internal animation frame counter, not the game tick counter.

---

## Connections to Other Domains

- **`src/game/actors/character.cpp`**: `smCHAR::RecvPlayData()`, `smCHAR::SendCharInfo()`, `MakeTransPlayData()` — actual character movement/state deserialization and serialization.
- **`src/persistence/characters/record.cpp`**: `rsRECORD_DBASE` — character save/load packet assembly and parsing; referenced as `lpRecorder` in `rsTRANS_SERVER`.
- **`src/network/transport/AreaServer.cpp`**: Area server connect/disconnect thread, `RecvAreaServerMap()`, `lpWSockServer_Area[]` arrays, `AreaSetObjectSerial()`.
- **`src/game/combat/Damage.cpp`**: `dm_DecodePacket()`, `dm_EncodePacket()`, `dm_GetDamgeChkSum_S2V()` — damage packet static encode/decode and integrity checks.
- **`src/client/cracker.cpp`**: `CheckCracker()` — anti-tamper window check called from `netplay.cpp`.
- **`src/sinbaram/`**: `sinRecvMessage()` — shop/NPC packet routing on the server side.
- **`src/server/onserver.h`** / **`src/server/OnSever.cpp`**: When `_W_SERVER` is defined, `Serv_ConnectPlayer()` / `Serv_DisconnectPlayer()` replace the client paths in `ConnectPlayer()` / `DisconnectPlayer()`.
- **`src/app/WinMain.cpp:1073`**: Window procedure dispatching `SWM_RECVSUCCESS` to `RecvPlayData()`.
- **`src/app/playmain.cpp`**: Owns `cSection` critical section and `PlayCounter`; calls `NetWorkPlay()` and `PlayRecvMessageQue()` each frame.
- **`src/app/config/NetType.h`**: Controls `_USE_DYNAMIC_ENCODE` (commented out), `_W_SERVER`, anti-cheat SDK flags.

Cross-link: see `docs/networking/protocol-packets.md` for the complete opcode table with byte layouts.
