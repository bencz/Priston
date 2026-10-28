# Packets: Anti-Cheat, Control, and Billing Plane

**Scope** – Every packet that belongs to the protection and control plane: anti-cheat handshakes (XTrap, XignCode, nProtect GameGuard), dynamic-code-execution shellcode (FUNCTION\_MEM / fnChkMem2 / PACKET\_DYNFUNC), CHECK\_\* integrity packets, WARNING\_\*, SET\_BLACKLIST/2/3, ENCODE\_\*, kick/disconnect (CLOSECLIENT), GM/admin control, and the time/billing subsystem (ExpGameTime, SOD, premium items, VERSION/patch).

**Source file encoding** – All `.cpp`/`.h` source files are EUC-KR. Comments visible in this document are translated from the Korean originals.

**Cross-references**
- `docs/systems/anticheat-and-security.md` – high-level anti-cheat design
- `docs/server/database-and-sql.md` – SQL DLL interface and billing tables
- `docs/web/webserver-billing.md` – web-facing billing endpoint

---

## 1. Transport Layer Recap

All packets travel over TCP via the `smWINSOCK` class (`src/network/transport/smwsock.h:142`).

### 1.1 Socket Variables (client side, `src/network/dispatch/netplay.cpp`)

| Variable | Role |
|---|---|
| `smWsockServer` | Primary game server connection |
| `smWsockDataServer` | Data server (billing/stat tracking) |
| `smWsockUserServer` | User server (may alias `smWsockServer`) |
| `smWsockExtendServer` | Extend server (may alias `smWsockServer`) |
| `lpWSockServer_Area[0/1]` | Area servers (zone-local connections) |

### 1.2 Send Methods

| Method | Cipher applied? |
|---|---|
| `Send()` | None – raw bytes |
| `Send2()` | Static `EncodePacket()` / `EncodePacket2()` |
| `Send3()` | Same as `Send2()` but acquires socket critical section |

### 1.3 XOR Stream Cipher Fields (per socket, `src/network/transport/smwsock.h:198-200`)

```cpp
DWORD  dwEncPacketCode;   // 32-bit rolling packet code used as seed
BYTE   bEncXor;           // outbound XOR byte
BYTE   bDecXor;           // inbound XOR byte
```

Server-side equivalents live in `rsPLAYINFO` (`src/network/protocol/smPacket.h:1120-1122`):
```cpp
DWORD  dwDecPacketCode;   // packet cipher code
BYTE   bPacketXor[2];     // [0]=enc XOR  [1]=dec XOR
```

### 1.4 Replay Prevention (per socket, `src/network/transport/smwsock.h:139,177-181`)

```cpp
#define ENC_PACKET_REC_MAX  16
int  EncPacketSendCount;               // monotonically increasing send counter
int  EncPacketRecvCount;               // expected next receive counter
int  EncRecvPackets[ENC_PACKET_REC_MAX]; // ring buffer of last 16 sequence numbers
int  EncRecvPacketCnt;
```

Check at receive time (`src/network/dispatch/netplay.cpp:1596-1605`):
1. `CheckEncRecvPacket(cnt)` returns TRUE if the counter is already in the ring → drop as replay.
2. If `cnt < (EncPacketRecvCount - ENC_PACKET_REC_MAX)` → drop as too old.
3. Otherwise `PushEncRecvPacket(cnt)` to register it.

### 1.5 Encode/Decode Function Pointers (`src/network/transport/smwsock.h:325-326`)

```cpp
extern LPFN_EncodePacket  fnEncodePacket;
extern LPFN_DecodePacket  fnDecodePacket;
```

`_USE_DYNAMIC_ENCODE` is commented out in `src/app/config/NetType.h`; the dynamic path is therefore **disabled** in this build. When `fnDecodePacket` is NULL the ENCODE\_PACKET2 branch returns FALSE (drops the packet). See `src/network/dispatch/netplay.cpp:1582-1587`.

### 1.6 Assembly Code Offsets (`src/network/transport/smwsock.h:328-335`)

These are offsets into the `smwsock_EncodePacket_AsmCode` blob that the dynamic-encode shellcode system patches at runtime:

```
POS_ENC_START    = 0x000   // start of encode function
POS_ENC_PACCODE  = 0x00B   // patch offset: packet code field
POS_ENC_XOR      = 0x074   // patch offset: XOR byte
POS_DEC_START    = 0x0A0   // start of decode function
POS_DEC_XOR      = 0x11A   // patch offset: XOR byte
ENC_PACKET_ASM_SIZE = 0x150
```

---

## 2. Base Packet Structure

Every packet begins with the `smTRANS_COMMAND` header (`src/network/protocol/smPacket.h:983-992`, 24 bytes):

```cpp
struct smTRANS_COMMAND {
    int size;    // total packet length in bytes
    int code;    // opcode (smTRANSCODE_*)
    int LParam;
    int WParam;
    int SParam;
    int EParam;
};
```

The opcode sits at `IPData[1]` (bytes 4-7) when the receive buffer is cast to `DWORD *`. The dispatch switch in `rsTRANS_SERVER::RecvMessage()` (`src/network/dispatch/netplay.cpp:1627`) branches on this value.

---

## 3. Packet Encoding Layer (ENCODE\_PACKET / ENCODE\_PACKET2)

### 3.1 ENCODE\_PACKET

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_ENCODE_PACKET` |
| Hex value | `0x80010000` |
| Source | `src/network/protocol/smPacket.h:214` |
| Direction | Server → Client (also Client → Server for encoded uplink) |
| Socket | All sockets |

**Payload** – the entire inner packet is XOR-encrypted using the static `EncodePacket()` algorithm. The top 16 bits of the opcode field (`0x8001xxxx`) carry the frame marker; the lower 16 bits carry the per-packet sequence counter.

**Receive path** (`src/network/dispatch/netplay.cpp:1572-1615`):
```cpp
dwEncCode = (IPData[1] & 0xFFFF0000);
if (dwEncCode == smTRANSCODE_ENCODE_PACKET || dwEncCode == smTRANSCODE_ENCODE_PACKET2) {
    // ...
    if (dwEncCode == smTRANSCODE_ENCODE_PACKET2) {
        if (fnDecodePacket)
            dwDataKey = fnDecodePacket((BYTE *)pData->Buff, (BYTE *)smEncData.Buff);
        else return FALSE;          // dynamic decode not loaded
    } else
        dwDataKey = DecodePacket((BYTE *)pData->Buff, (BYTE *)smEncData.Buff);

    cnt = dwDataKey & 0xFFFF;       // sequence counter
    // replay checks (see §1.4)
}
```

### 3.2 ENCODE\_PACKET2

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_ENCODE_PACKET2` |
| Hex value | `0x90010000` |
| Source | `src/network/protocol/smPacket.h:215` |

Uses the dynamic function pointer `fnDecodePacket`. Because `_USE_DYNAMIC_ENCODE` is disabled, this branch **always** returns FALSE in the current build – any packet arriving with this marker is dropped silently.

---

## 4. Heartbeat / Network-State Packets (CHECK\_NETSTATE family)

Sent every 4 seconds by `TransCheckNetwork()` (`src/network/dispatch/netplay.cpp:7394`).

### 4.1 CHECK\_NETSTATE

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_CHECK_NETSTATE` |
| Hex | `0x4847008B` |
| Source | `src/network/protocol/smPacket.h:34` |
| Direction | Client → Primary game server |
| Socket | `smWsockServer` |
| Struct | `smTRANS_COMMAND` (24 bytes) |

**Payload fields** (`src/network/dispatch/netplay.cpp:7469-7474`):

| Field | Content |
|---|---|
| `WParam` | `dwTime` = elapsed game time (computed from `dwConnectedClientTime` + `dwConnectedServerTime`) |
| `LParam` | `dwCheckNetCount` (monotonically incrementing heartbeat sequence) |
| `SParam` | `GetSafeCode2() + ((dwMemError ^ dwPlayTime) - 8080)` – obfuscated integrity token |
| `EParam` | `dwMemFunChkCode` – result of the last `funcCheckMemSum()` call, packed as `(checksum << 16) | (funcAddr & 0xFFFF)` |

**Server receive handler:** `src/Server/OnSever.cpp` handles CHECK_NETSTATE and
CHECK_NETSTATE2 together. After its notice and experience/money-report timeout
checks, it puts its current tick in SParam, clears LParam/WParam/EParam, sets
size to 24 and replies with Send2. The non-old-server timeout branch can schedule
disconnection and exit before that reply; this is not an unconditional echo.

**Client receive handler** (`src/network/dispatch/netplay.cpp`, CHECK_NETSTATE case):
- Converts `SParam` back to game-world time via `ConvSysTimeToGameTime()`.
- Adjusts `dwGameWorldTime` if drift > 10 units.
- An accepted correction immediately calls `UpdateGameClockFromWorldTime`, so
  hour, minute and the sub-minute presentation timestamp reflect the same
  received world time. Units here are game minutes (800 server milliseconds),
  not real minutes; see [world clock ownership](client-netplay.md#world-clock-ownership).
- Sets `dwLastRecvGameServerTime = GetCurrentTime()` and `rsRecvServer = TRUE`.
- When DebugMode and DisplayDebug are both set, adds the `Recv(1)` chat marker.
  This active case does not dispatch nProtect or function-checksum work from
  LParam/WParam/EParam.

### 4.2 CHECK\_NETSTATE2 / CHECK\_NETSTATE20

| Constant | Hex | Source line |
|---|---|---|
| `smTRANSCODE_CHECK_NETSTATE2` | `0x4847008E` | `src/network/protocol/smPacket.h:40` |
| `smTRANSCODE_CHECK_NETSTATE20` | `0x5047008E` | `src/network/protocol/smPacket.h:251` |

- Direction: Client → Data server (`smWsockDataServer`).
- Payload: same `smTRANS_COMMAND` with identical fields as CHECK\_NETSTATE.
- Client receive handler (`src/network/dispatch/netplay.cpp:2757-2776`): same nProtect and `funcCheckMemSum` logic; sets `dwLastRecvGameServerTime2` and `rsRecvDataServer = TRUE`.

### 4.3 CHECK\_NETSTATE3

| Constant | Hex | Source line |
|---|---|---|
| `smTRANSCODE_CHECK_NETSTATE3` | `0x4847008F` | `src/network/protocol/smPacket.h:41` |

- Direction: Client → User server (`smWsockUserServer`).
- Client receive handler (`src/network/dispatch/netplay.cpp:2779-2783`): sets `dwLastRecvGameServerTime3` and `rsRecvUserServer = TRUE`. No nProtect or memory-check logic.

### 4.4 CHECK\_NETSTATE4 / CHECK\_NETSTATE5

| Constant | Hex | Source line |
|---|---|---|
| `smTRANSCODE_CHECK_NETSTATE4` | `0x48470090` | `src/network/protocol/smPacket.h:42` |
| `smTRANSCODE_CHECK_NETSTATE5` | `0x48470091` | `src/network/protocol/smPacket.h:43` |

- Direction: Client → Extend server (`smWsockExtendServer`) or area server.
- Client receive handler (`src/network/dispatch/netplay.cpp:2785-2803`): updates `lpWSockServer_Area[0/1]->dwDeadLockTime` if in area-server mode, otherwise sets `dwLastRecvGameServerTime4` and `rsRecvExtendServer = TRUE`.

---

## 5. Version / Server-Info Handshake

### 5.1 VERSION

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_VERSION` |
| Hex | `0x4847008A` |
| Source | `src/network/protocol/smPacket.h:32` |
| Direction | Server → Client |
| Socket | `smWsockDataServer` or `smWsockServer` |
| Struct | `smTRANS_COMMAND` (24 bytes) |

**Client receive handler** (`src/network/dispatch/netplay.cpp:2713-2724`):
- If incoming socket is `smWsockDataServer`: copies the command into `TransServerConnectInfo`.
- Calls `CheckServerInfo(lpTransCommand)` on either data-server or game-server socket.
- `CheckServerInfo()` validates the server version, compares with `CLIENT_VERSION_NUM` constants defined at `src/network/dispatch/netplay.cpp:89-172`, and determines the session's `Client_Version` field in `rsPLAYINFO`.

### 5.2 SERVER\_INFO

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_SERVER_INFO` |
| Hex | `0x484700C0` |
| Source | `src/network/protocol/smPacket.h:133` |
| Direction | Server → Client |
| Struct | UNVERIFIED – contains server name, IP/port list, and web-DB connection string |

**Server-side action** (`src/server/OnSever.cpp:2618`): On receipt, calls `web_DB_ip_port_init()` to initialise the web-database connection parameters.

### 5.3 TRANS\_SERVER\_LIST struct (`src/network/protocol/smPacket.h:2394-2405`)

```cpp
struct TRANS_SERVER_LIST {
    int   size, code;
    char  szServerName[16];
    DWORD dwServerTime_t;      // Unix timestamp of server
    int   ClanTicket;
    int   dwTemp[1];
    int   ClanServerCount;
    int   ServerCount;
    _TRANS_SERVER_INFO ServerInfo[TRANS_SERVER_MAX];
};

struct _TRANS_SERVER_INFO {
    char  szServerName[32];
    char  szServerIp1[20];
    char  szServerIp2[20];
    char  szServerIp3[20];
    DWORD dwServerPort1;
    DWORD dwServerPort2;
    DWORD dwServerPort3;
    DWORD ConnState;
};
```

---

## 6. Dynamic Code Execution Protocol

This is the most security-critical subsystem. The server sends x86 machine-code shellcode inside a `TRANS_FUNC_MEMORY` packet; the client executes it as a function to verify memory integrity, then reports the result.

### 6.1 TRANS\_FUNC\_MEMORY struct (`src/network/protocol/smPacket.h:2684-2688`)

```cpp
struct TRANS_FUNC_MEMORY {
    int  size, code;
    int  Param[8];      // Param[0]=target address, Param[1]=byte length
    char szData[6000];  // shellcode blob (or truncated to 300+rand()%80 bytes)
};
```

### 6.2 FUNCTION\_MEM (variant 1 – raw address probe)

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_FUNCTION_MEM` |
| Hex | `0x50320420` |
| Source | `src/network/protocol/smPacket.h:347` |
| Direction | Server → Client |
| Socket | `lpPlayInfo->lpsmSock` (via `rsSendFuncMemToClient()`) |

**Server send path** (`src/server/ClientFuncPos.cpp:213-246`):
1. Zeros a `TRANS_FUNC_MEMORY`.
2. Sets `size = 300`, `code = smTRANSCODE_FUNCTION_MEM`.
3. Sets `Param[0] = dwFuncMem` (VA of function to checksum), `Param[1] = dwLen` (byte count).
4. Copies `BCode_funcCheckMemSum[300]` – a pre-compiled x86 checksumming stub – into `szData`.
5. Sends via `lpPlayInfo->lpsmSock->Send2(...)`.
6. Records `lpPlayInfo->dwClientFuncChk_1 = dwFuncMem` and increments `ClientFunChk1_Count`.

**Client receive handler** (`src/network/dispatch/netplay.cpp:3563-3566`):
```cpp
case smTRANSCODE_FUNCTION_MEM:
    RecvMemFuncData((TRANS_FUNC_MEMORY *)pData->Buff);
    break;
```
`RecvMemFuncData()` implementation is at `src/network/dispatch/netplay.cpp` (line approximately 965-996) – sets up `fnChkMem` function pointer, then executes the shellcode to compute a memory checksum, stores the result in `dwMemFunChkCode` for subsequent transmission inside the next CHECK\_NETSTATE heartbeat's `EParam`.

### 6.3 FUNCTION\_MEM2 (variant 2 – live shellcode + immediate response)

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_FUNCTION_MEM2` |
| Hex | `0x48478300` |
| Source | `src/network/protocol/smPacket.h:185` |
| Direction | Server → Client, then Client → Server (response reuses same opcode) |
| Socket | Inbound: `lpPlayInfo->lpsmSock`. Outbound response: `smWsockDataServer` |

**Server send path** (`src/server/ClientFuncPos.cpp:250-292`):
1. Looks up `TRANS_CLIENT_FUNPOS` for the player's `Client_Version`.
2. Sets `size = 300 + rand()%80` (randomised length to frustrate pattern matching).
3. Sets `code = smTRANSCODE_FUNCTION_MEM2`.
4. Fills `Param[0]`, `Param[1]` from the stored function-position table.
5. Copies `BCode_funcCheckMemSum` into `szData`.
6. Records `lpPlayInfo->dwClientFuncChk_1`.

**Client receive + execute + respond** (`src/network/dispatch/netplay.cpp:999-1015`):
```cpp
int RecvMemFuncData2(TRANS_FUNC_MEMORY *TransFuncMem)
{
    smTRANS_COMMAND smTransCommand;
    smTransCommand.size = -1;

    // Cast szData to function pointer and call it
    fnChkMem2 = (LPFN_CheckMem)((void *)TransFuncMem->szData);
    fnChkMem2(TransFuncMem, &smTransCommand);

    ZeroMemory(TransFuncMem, 1500);   // scrub shellcode from memory

    if (smTransCommand.size > 0 && smWsockDataServer) {
        smTransCommand.code = smTRANSCODE_FUNCTION_MEM2;
        smWsockDataServer->Send2((char *)&smTransCommand, smTransCommand.size, TRUE);
    }
    return TRUE;
}
```

The function pointer type is (`src/network/dispatch/netplay.cpp:252`):
```cpp
typedef DWORD (*LPFN_CheckMem)(TRANS_FUNC_MEMORY*, smTRANS_COMMAND*);
LPFN_CheckMem fnChkMem2;
```

**Response packet** (Client → Data server): opcode `smTRANSCODE_FUNCTION_MEM2` (`0x48478300`), struct `smTRANS_COMMAND`. The shellcode populates `smTransCommand` with the checksum result and sets `size > 0` to trigger the send.

**Server verification** (`src/server/ClientFuncPos.cpp:367-418`):
- `rsCompClientFuncMem2()` extracts `dwFunLow_Code = dwFuncCode & 0xFFFF` and `dwChkLow_Code = dwFuncCode >> 16`.
- Looks up `lpTransClientFuncPos->dwFuncValue[]` for a match.
- On mismatch: calls `rsSendGameServer_FuncError(lpPlayInfo, 1, 0)` and sets `dwFuncChkErrorFlag`.

### 6.4 FUNCTON\_RESULT

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_FUNCTON_RESULT` (note typo in source) |
| Hex | `0x50320430` |
| Source | `src/network/protocol/smPacket.h:349` |

UNVERIFIED – usage not observed in the analysed sections of `netplay.cpp`; may be an older variant of the result path.

### 6.5 DAMAGE\_ENCODE\_MEM

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_DAMAGE_ENCODE_MEM` |
| Hex | `0x50322F00` |
| Source | `src/network/protocol/smPacket.h:458` |
| Direction | Server → Client |
| Struct | `TRANS_FUNC_MEMORY` |

**Client receive handler** (`src/network/dispatch/netplay.cpp:3746-3749`):
```cpp
case smTRANSCODE_DAMAGE_ENCODE_MEM:
    RecvDamagePacketModule((TRANS_FUNC_MEMORY *)pData->Buff);
    break;
```
`RecvDamagePacketModule()` installs shellcode that controls how damage packets are encoded. UNVERIFIED – full implementation not in the analysed range.

### 6.6 DAMAGE\_ENCODE\_MEM2

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_DAMAGE_ENCODE_MEM2` |
| Hex | `0x50322EC0` |
| Source | `src/network/protocol/smPacket.h:459` |
| Direction | Server → Client |
| Struct | `TRANS_FUNC_MEMORY` |

**Client receive handler** (`src/network/dispatch/netplay.cpp:3751-3754`):
```cpp
case smTRANSCODE_DAMAGE_ENCODE_MEM2:
    RecvDamagePacketModule2((TRANS_FUNC_MEMORY *)pData->Buff);
    break;
```

### 6.7 PACKET\_DYNFUNC

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_PACKET_DYNFUNC` |
| Hex | `0x50323000` |
| Source | `src/network/protocol/smPacket.h:462` |
| Direction | Server → Client |
| Struct | `TRANS_FUNC_MEMORY` |

**Client receive handler** (`src/network/dispatch/netplay.cpp:3756-3759`):
```cpp
case smTRANSCODE_PACKET_DYNFUNC:
    RecvDynPacketModule((TRANS_FUNC_MEMORY *)pData->Buff);
    break;
```
`RecvDynPacketModule()` installs the dynamic encode/decode function pointers (`fnEncodePacket` / `fnDecodePacket`). In the current build with `_USE_DYNAMIC_ENCODE` commented out these pointers are never set, so the ENCODE\_PACKET2 path is a dead code path.

### 6.8 Client Function Position – GETCLIENT\_FUNCPOS / CLIENT\_FUNCPOS

#### GETCLIENT\_FUNCPOS (Server → Client challenge)

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_GETCLIENT_FUNCPOS` |
| Hex | `0x50320410` |
| Source | `src/network/protocol/smPacket.h:344` |

**Client receive handler** (`src/network/dispatch/netplay.cpp:3558-3561`):
```cpp
case smTRANSCODE_GETCLIENT_FUNCPOS:
    SendClientFuncPos();
    break;
```
The client responds by sending its function-address table.

#### CLIENT\_FUNCPOS (Client → Server response)

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_CLIENT_FUNCPOS` |
| Hex | `0x50320400` |
| Source | `src/network/protocol/smPacket.h:342` |
| Direction | Client → Server |
| Struct | `TRANS_CLIENT_FUNPOS` |

```cpp
struct TRANS_CLIENT_FUNPOS {
    int   size, code;
    int   ClientVersion;
    DWORD dwFunc_CheckMemSum;
    int   FuncCount;
    sFUNC_VALUE dwFuncValue[dwFUNC_VALUE_MAX];  // array of { dwFunc, dwLen, dwChkSum }
};
```

**Server handler** (`src/server/ClientFuncPos.cpp`): `rsRecvClientFuncPos()` stores the function-position table keyed by `ClientVersion`. Tables are persisted in `FuncBox<version>.dat` files. Up to `CLIENT_FUNC_POS_MAX = 8` different client versions are tracked.

#### FUNCERROR (Server → Client on mismatch)

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_FUNCERROR` |
| Hex | `0x48478200` |
| Source | `src/network/protocol/smPacket.h:182` |

Sent by `rsSendGameServer_FuncError()` when the checksum response does not match the expected value. No client-side handler case is visible in the analysed dispatch; the client may handle it implicitly or via a default disconnect.

---

## 7. Anti-Cheat: nProtect GameGuard

Compiled under `#ifdef _npGAME_GUARD_AUTH` (requires `nProtect\CSAuth.lib`, `src/network/protocol/smPacket.h:9-12`).

### 7.1 NPROTECT

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_NPROTECT` |
| Hex | `0x50320700` |
| Source | `src/network/protocol/smPacket.h:357` |
| Direction | Server → Client |
| Struct | `smTRANS_COMMAND` |

**Client receive handler** (`src/network/dispatch/netplay.cpp:3606-3614`):
```cpp
case smTRANSCODE_NPROTECT:
    switch (((smTRANS_COMMAND *)pData->Buff)->WParam) {
        case 100:
            Remove_nProtect();
            break;
    }
    break;
```
`WParam = 100` instructs the client to unload the nProtect module. Other `WParam` values are not handled in the dispatched code.

**nProtect heartbeat**: the CHECK\_NETSTATE handler (`src/network/dispatch/netplay.cpp:2740-2744`) calls `Check_nProtect()` whenever `LParam != 0` is set in the inbound heartbeat, checking that the nProtect module is still loaded. Failure sets `quit = TRUE` (terminates the game session).

Server-side: `LoadAuthTable("CSAuth.tab")` and `LoadAuthIndex("CSAuth.idx")` called during server init (`src/server/OnSever.cpp:1464`).

### 7.2 GAMEGUARD\_AUTH

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_GAMEGUARD_AUTH` |
| Hex | `0x50320710` |
| Source | `src/network/protocol/smPacket.h:358` |
| Direction | Server → Client |
| Struct | `smTRANS_COMMAND_DWORD` (UNVERIFIED exact layout) |

**Client receive handler** (`src/network/dispatch/netplay.cpp:3616-3619`):
```cpp
case smTRANSCODE_GAMEGUARD_AUTH:
    npAuth(((smTRANS_COMMAND_DWORD *)pData->Buff)->WParam);
    break;
```
`npAuth()` passes the auth challenge value to the nProtect GameGuard module. Also defined in `src/network/protocol/smPacket.h:953`:
```cpp
struct npGAME_GUARD_AUTH_INFO {
    // UNVERIFIED layout – fields not visible in analysed lines
};
```

---

## 8. Anti-Cheat: XTrap

Compiled under `#ifdef _XTRAP_GUARD_4_` (client) / `#ifdef _XTRAP_GUARD_4_SERVER` (server). These defines are set inside `src/network/protocol/smPacket.h:1063-1077`.

### 8.1 XTRAP\_PACKET

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_XTRAP_PACKET` |
| Hex | `0x48470300` |
| Source | `src/network/protocol/smPacket.h:1032` (first occurrence at `_xTrap_GUARD`) and `src/network/protocol/smPacket.h:1078` (`_XTRAP_GUARD_4_`) |
| Direction | Bidirectional (Server ↔ Client) |

### 8.2 Structs (`src/network/protocol/smPacket.h:1036-1053`)

```cpp
// Legacy (non-v4) XTrap
struct smTRANS_XTRAP_ADDR {
    smTRANS_COMMAND smTransCommand;
    char Addr[528];            // CREATEKF_IN_SIZE == XC_ADDR_SIZE
};
struct smTRANS_XTRAP_SECURITY {
    smTRANS_COMMAND smTransCommand;
    char serialkey[1088];      // CREATEKF_OUT_SIZE == XC_CLIENTBUF_SIZE
};
struct smXTRAP_PLAYINFO {
    XC_KEYVALUE KeyValue[2];
    DWORD       dwKeyGenTime;
    int         KeyGenWaitCount;
};
```

For XTrap v4, the `PacketBuf` uses `XTRAP_CC4_BUFFERSIZE_COMMUNICATION_BASE` (`src/network/protocol/smPacket.h:1085`).

**Constants** (`src/network/protocol/smPacket.h:1033-1034`):
```
smXTRAP_COMMAND_LOGIN    = 0x00001000
smXTRAP_COMMAND_SECURITY = 0x00001010
```

**Client receive handler** (`src/network/dispatch/netplay.cpp:4281-4284`):
```cpp
#ifdef _XTRAP_GUARD_4_CLIENT
case smTRANSCODE_XTRAP_PACKET:
    XTrap_Recv((smTRANS_COMMAND *)pData->Buff, smWsockDataServer);
    break;
#endif
```
Also present at `src/network/dispatch/netplay.cpp:4061-4063` under `#ifdef _xTrap_GUARD`.

**Server functions** (behind `#ifdef _XTRAP_GUARD_4_SERVER`, `src/server/OnSever.cpp:1358-1410`):
- `rsXTrap_Login()` – handles login handshake.
- `rsXTrap_Init()` – initialises XTrap session state in `rsPLAYINFO::XTrapCS_Session_Buf` (`src/network/protocol/smPacket.h:1631`).

---

## 9. Anti-Cheat: XignCode

Compiled under `#ifdef _XIGNCODE_CLIENT` (client) / `#ifdef _XIGNCODE_SERVER` (server).

### 9.1 XIGNCODE\_PACKET

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_XIGNCODE_PACKET` |
| Hex | `0x48470400` |
| Source | `src/network/protocol/smPacket.h:1016` |
| Direction | Bidirectional |

### 9.2 XIGNCODE\_START

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_XIGNCODE_START` |
| Hex | `0x48470500` |
| Source | `src/network/protocol/smPacket.h:1017` |

### 9.3 XIGNCODE\_PACKET struct (`src/network/protocol/smPacket.h:999-1003`)

```cpp
#define PACKET_SIZE 512
typedef struct _XIGNCODE_PACKET {
    int  size;
    int  code;
    BYTE data[PACKET_SIZE];   // 512-byte opaque XignCode payload
} XIGNCODE_PACKET;
```

### 9.4 XIGNCODE\_TempData (per-player server state) (`src/network/protocol/smPacket.h:1005-1013`)

```cpp
typedef struct _XIGNCODE_TempData {
    BOOL   m_type;
    BOOL   m_ceComplete;
    DWORD  dwWaitTime_NC;
    DWORD  dwWaitTime_CE;
    BOOL   dwClientReady;
    HANDLE xigncode_handle;
    int    m_pcount;
} XIGNCODE_TempData;
```
Stored in `rsPLAYINFO::Xigncode_tempdata` (`src/network/protocol/smPacket.h:1636`).

**Client receive handler** (`src/network/dispatch/netplay.cpp:4288-4293`):
```cpp
#ifdef _XIGNCODE_CLIENT
case smTRANSCODE_XIGNCODE_PACKET:
    XIGNCODE_PACKET *pack = (XIGNCODE_PACKET *)pData->Buff;
    Xigncode_Client_Recv(smWsockDataServer, pack);
    break;
#endif
```

**Server functions** (`src/server/OnSever.cpp:1278-1282`):
```
rsXignCode_selected_code_SendPacket()  // sends the challenge code
rsXignCode_resultCode_Verify()         // verifies the response
rsXignCode_recordLog()                 // records result to log
```

---

## 10. Hack Detection and Blacklist Reporting

### 10.1 SET\_BLACKLIST (primary hack report)

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_SET_BLACKLIST` |
| Hex | `0x48470033` |
| Source | `src/network/protocol/smPacket.h:66` |
| Direction | Client → Data server |
| Socket | `smWsockDataServer` |
| Struct | `smTRANS_COMMAND` |

**Send function `SendSetHackUser(int StopGame)`** (`src/network/dispatch/netplay.cpp:7873-7897`):
```
TransCommand.WParam = StopGame    // non-zero = stop the game / ban
TransCommand.LParam = 0
TransCommand.SParam = 0
WarningHack = StopGame
```
When `WarningHack != 0`, sets `DisconnectServerCode = 4` and `DisconnectFlag = GetCurrentTime()` to trigger immediate disconnect.

**Send function `SendSetHackUser2(int Type, int LParam)`** (`src/network/dispatch/netplay.cpp:7901-7917`):
- Same opcode `smTRANSCODE_SET_BLACKLIST`.
- Does NOT set `WarningHack` or trigger disconnect.
- `WParam = Type`, `LParam = LParam`.
- Sends to `smWsockDataServer`.

### 10.2 SET\_BLACKLIST2

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_SET_BLACKLIST2` |
| Hex | `0x48478400` |
| Source | `src/network/protocol/smPacket.h:188` |
| Direction | Client → Data server |

**Send function `SendSetHackUser3(int Type, int LParam, int SParam)`** (`src/network/dispatch/netplay.cpp:7764-7779`):
```
TransCommand.WParam = Type
TransCommand.LParam = LParam
TransCommand.SParam = SParam
```

### 10.3 SET\_BLACKLIST3

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_SET_BLACKLIST3` |
| Hex | `0x48478500` |
| Source | `src/network/protocol/smPacket.h:190` |

Send path UNVERIFIED in the analysed code.

### 10.4 SET\_ITEMCOPYLIST

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_SET_ITEMCOPYLIST` |
| Hex | `0x48470034` |
| Source | `src/network/protocol/smPacket.h:67` |
| Direction | Client → Data server |

**Send function `SendCopyItemUser(int CopyItemCount)`** (`src/network/dispatch/netplay.cpp:7939-7955`):
```
TransCommand.WParam = CopyItemCount
```
Reports item duplication detection to the data server.

### 10.5 FINDCRACK / FINDCRACK2 (crack process detection)

#### FINDCRACK

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_FINDCRACK` |
| Hex | `0x48470036` |
| Source | `src/network/protocol/smPacket.h:69` |
| Direction | Client → Data server |

**Send function `CheckCracker()`** (`src/network/dispatch/netplay.cpp:7783-7806`):
```cpp
len = lstrlen(szName) + 9;
strcpy(TransBuff + 8, szName);   // cracker process name
((int *)TransBuff)[0] = len;
((int *)TransBuff)[1] = smTRANSCODE_FINDCRACK;
smWsockDataServer->Send2(TransBuff, len, TRUE);
```
The payload is a variable-length packet with `szName` at offset 8.

Also has an overload `CheckCracker(TRANS_FIND_CRACKER *lpTransFindCrack)` that uses the `TRANS_FIND_CRACKER` struct.

#### FINDCRACK2

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_FINDCRACK2` |
| Hex | `0x48470046` |
| Source | `src/network/protocol/smPacket.h:79` |
| Direction | Client → Game server |

**Send function `SendCrackWindow(HWND hWnd)`** (`src/network/dispatch/netplay.cpp:7850-7869`):
```cpp
GetWindowText(hWnd, szName, 32);
((int *)TransBuff)[1] = smTRANSCODE_FINDCRACK2;
smWsockServer->Send2(TransBuff, len, TRUE);
```
Reports a window title (suspected cheat tool) to the game server.

#### TRANS\_FIND\_CRACKER struct (`src/network/protocol/smPacket.h:2266-2280`)

```cpp
#define FIND_CRACK_LIST_MAX  64

struct _CRACK_NAME {
    char szName1[12];    // process name fragment 1
    char szName2[12];    // process name fragment 2
    char szClass[12];    // window class name
};

struct TRANS_FIND_CRACKER {
    int  size, code;
    int  FindCounter;
    _CRACK_NAME CrackName[FIND_CRACK_LIST_MAX];  // 64 entries = 2304 bytes
    char szTemp[128];
};
```

### 10.6 MODULE\_WARNIG

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_MODULE_WARNIG` |
| Hex | `0x48470037` |
| Source | `src/network/protocol/smPacket.h:70` |

UNVERIFIED – send/receive path not observed in analysed sections.

### 10.7 HACKTRAP

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_HACKTRAP` |
| Hex | `0x50320A90` |
| Source | `src/network/protocol/smPacket.h:390` |
| Direction | Server → Client (UNVERIFIED) |

Server send function: `rsRecvHackTrap()` at `src/server/OnSever.cpp:1181`. Full payload layout UNVERIFIED.

### 10.8 BAD\_PLAYER

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_BAD_PLAYER` |
| Hex | `0x48478600` |
| Source | `src/network/protocol/smPacket.h:193` |

Sent by server to flag an abusive player. Client-side handler UNVERIFIED in the analysed dispatch.

### 10.9 WARNING\_CLIENT

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_WARNING_CLIENT` |
| Hex | `0x50322060` |
| Source | `src/network/protocol/smPacket.h:428` |

### 10.10 WARNING\_SKILL

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_WARNING_SKILL` |
| Hex | `0x50322080` |
| Source | `src/network/protocol/smPacket.h:429` |

Client-side handlers for WARNING\_CLIENT and WARNING\_SKILL are UNVERIFIED in the analysed range.

### 10.11 WARNING\_BLINK\_ATT

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_WARNING_BLINK_ATT` |
| Hex | `0x50321010` |
| Source | `src/network/protocol/smPacket.h:415` |

UNVERIFIED – possibly a rapid-attack warning.

### 10.12 FIX\_ATTACK

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_FIX_ATTACK` |
| Hex | `0x48478700` |
| Source | `src/network/protocol/smPacket.h:196` |

Server sends to correct an invalid attack position. Client-side handler UNVERIFIED.

### 10.13 DEAD\_PLAYER (server-forced death)

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_DEAD_PLAYER` |
| Hex | `0x48478800` |
| Source | `src/network/protocol/smPacket.h:198` |
| Direction | Server → Client |
| Struct | `smTRANS_COMMAND` |

**Client receive handler** (`src/network/dispatch/netplay.cpp:3587-3599`):
Forces the local player into dead state: `SetMotionFromCode(CHRMOTION_STATE_DEAD)`, calls `DeadPlayerExp()`, `SaveGameData()`.

### 10.14 CLIENT\_ERROR

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_CLIENT_ERROR` |
| Hex | `0x48478900` |
| Source | `src/network/protocol/smPacket.h:201` |

UNVERIFIED.

---

## 11. Kick / Disconnect

### 11.1 CLOSECLIENT

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_CLOSECLIENT` |
| Hex | `0x484700E6` |
| Source | `src/network/protocol/smPacket.h:152` |
| Direction | Server → Client |
| Struct | `smTRANS_COMMAND` |

**Client receive handler** (`src/network/dispatch/netplay.cpp:3261-3266`):
```cpp
case smTRANSCODE_CLOSECLIENT:
    DisconnectServerCode = 0;
    Utils_Log(LOG_DEBUG, "SetDisconnectFlag: 13");
    DisconnectFlag = GetCurrentTime();
    break;
```
Sets the global `DisconnectFlag` to the current time; the main game loop detects this and terminates the session.

**Server send function**: `rsSendCloseClient()` at `src/server/OnSever.cpp:1189`.

### 11.2 SAVECLIENT (save-before-disconnect)

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_SAVECLIENT` |
| Hex | `0x484700E8` |
| Source | `src/network/protocol/smPacket.h:156` |
| Direction | Server → Client |
| Struct | `smTRANS_COMMAND` |

**Client receive handler** (`src/network/dispatch/netplay.cpp:3582-3585`):
```cpp
case smTRANSCODE_SAVECLIENT:
    SaveGameData();
    break;
```
Forces the client to save character data immediately.

---

## 12. Inventory and Economy Integrity

### 12.1 INVEN\_ERR\_ITEM

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_INVEN_ERR_ITEM` |
| Hex | `0x48478910` |
| Source | `src/network/protocol/smPacket.h:204` |

### 12.2 INVEN\_ERR\_MONEY

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_INVEN_ERR_MONEY` |
| Hex | `0x48478920` |
| Source | `src/network/protocol/smPacket.h:206` |

### 12.3 INVEN\_POSITION / INVEN\_POSITION2

| Constant | Hex | Source |
|---|---|---|
| `smTRANSCODE_INVEN_POSITION` | `0x48478930` | `src/network/protocol/smPacket.h:209` |
| `smTRANSCODE_INVEN_POSITION2` | `0x48478931` | `src/network/protocol/smPacket.h:210` |

Client-side handlers for all four inventory-error packets are UNVERIFIED in the analysed dispatch.

---

## 13. EXP/Money Anti-Cheat

### 13.1 CHECK\_EXPMONEY

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_CHECK_EXPMONEY` |
| Hex | `0x50320010` |
| Source | `src/network/protocol/smPacket.h:247` |
| Direction | Client → Game/User/Extend servers |
| Period | At most every 30 seconds |

**Send function `SendTotalExpMoney()`** (`src/network/dispatch/netplay.cpp:973-1001`):
- Checks `(dwLastSendTotalExpMoenyTime + 30000) > dwPlayTime`; if too soon, returns.
- Sends separate instances to `smWsockServer`, `smWsockUserServer` (if distinct), and `smWsockExtendServer` (if distinct), each with that server's own `sServerExp[n]`/`sServerMoney[n]` accumulators, as encoded packets (`Send2(..., TRUE)`).

**Struct** (`src/network/protocol/smPacket.h:2083-2106`), native little-endian layout pinned by `static_assert(sizeof(sSERVER_EXP) == 32)` and `static_assert(sizeof(TRANS_TOTAL_EXPMONEY) == 64)`:
```cpp
struct sSERVER_MONEY { int InputMoney; int Counter; int TotalX; int TotalY; int TotalZ; };   // 20 bytes
struct sSERVER_EXP {
    int          Counter;
    int          Reserved;
    std::int64_t InputExp;
    std::int64_t Total1;
    std::int64_t Total2;
};                                                                                        // 32 bytes
struct TRANS_TOTAL_EXPMONEY {
    int size, code;
    sSERVER_MONEY sServerMoney;
    sSERVER_EXP   sServerExp;
};                                                                                        // 64 bytes
```

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0 | 4 | `size` | 64 |
| 4 | 4 | `code` | `smTRANSCODE_CHECK_EXPMONEY` |
| 8 | 4 | `sServerMoney.InputMoney` | Money received from this server (client sum) |
| 12 | 4 | `sServerMoney.Counter` | Number of money receipts |
| 16 | 4 | `sServerMoney.TotalX` | Last `TRANS_ITEMINFO.x` (decode key) |
| 20 | 4 | `sServerMoney.TotalY` | Last `TRANS_ITEMINFO.y` (decode key 2) |
| 24 | 4 | `sServerMoney.TotalZ` | Last `TRANS_ITEMINFO.z` (masked server money total) |
| 28 | 4 | — | Alignment padding before the 8-byte-aligned `sSERVER_EXP` (never written explicitly; the client's stack packet is not zeroed) |
| 32 | 4 | `sServerExp.Counter` | Number of accepted EXP awards from this server |
| 36 | 4 | `sServerExp.Reserved` | 0 (the global `sServerExp[3]` is zero-initialised and `Reserved` is never written) |
| 40 | 8 | `sServerExp.InputExp` | `std::int64_t` sum of all accepted `TRANS_ADD_EXP::Exp` from this server |
| 48 | 8 | `sServerExp.Total1` | `std::int64_t` `Protect` of the last accepted award |
| 56 | 8 | `sServerExp.Total2` | `std::int64_t` `ExpOutCode` of the last accepted award |

`sSERVER_MONEY` and `sSERVER_EXP` are filled from `sServerMoney[0/1/2]` and `sServerExp[0/1/2]` which track cumulative receive/spend on a per-connection basis. The EXP slot is updated by `CheckServerExp()` (`netplay.cpp:1047`) for every accepted ADDEXP/ADDEXP_PARTY: `InputExp += Exp`, `Counter++`, `Total1 = Protect`, `Total2 = ExpOutCode`. Because `ExpOutCode = Protect ^ spEXP_Out`, `Total1 ^ Total2` equals the server's running total at the last award. `CheckServerExp()` itself calls `SendSetHackUser(83)` (report + `DisconnectServerCode = 4`) when `(Total1 ^ Total2) + 1600000 < InputExp`, all in `std::int64_t`. An ADDEXP packet the client does not apply is written to the client `DemoViewer.log` as `ADDEXP ignored: serial <n> exp <n> monster <found|not found>, already received <RecvExp>` (monster missing or already awarded) or `ADDEXP rejected: serial <n> exp <n> failed its protect code`.

**Server check `rsCheckTotalExpMoney()`** (`src/Server/OnSever.cpp:16212`, dispatched at line 23647):
- `Exp = Total1 ^ Total2` (`std::int64_t`).
- `Exp` is the running total the client acknowledged (the server's `spEXP_Out` embedded in the last award it processed). Awards the server sent after the client built its report are still in flight and are therefore not part of `InputExp`; the discrepancy check compares against `Exp`, never against the live `spEXP_Out`.
- One error each for: `Exp > spEXP_Out` (acknowledged total the server never sent); `InputExp > spEXP_Out` (client counted more than the server sent); `InputExp - Exp > std::int64_t{Level} * TOTAL_CHECK_EXP_MAX` (received total above the acknowledged total; `TOTAL_CHECK_EXP_MAX` = 100000, `smPacket.h`). A received total below the acknowledged one is not an error: it means the client did not apply some awards (for example `ADDEXP ignored ... monster not found` for a monster outside its view) and lost that EXP; the applied EXP is still validated against `TotalSubExp` when the character is saved.
- On any error the server writes one `DemoViewer.log` line with the full 64-bit values: `EXP total mismatch (<name>): client received <InputExp>, client acknowledged <Exp>, server sent <spEXP_Out>, tolerance <Level*100000>, checks ack>sent=<0|1> received>sent=<0|1> received-ack>tolerance=<0|1>`.
- On any error: `smTRANSCODE_SET_BLACKLIST` with `WParam = 6500`, `LParam = ClampExpToInt(InputExp)`, `SParam = ClampExpToInt(spEXP_Out)`, `EParam = rsServerConfig.ServerCode` is relayed to the data server with `rsSendDataServer()`, and `dwHopeDisconnectTime = now + 20 s` if no disconnect is pending. `ClampExpToInt()` (`OnSever.cpp:8330`) saturates a 64-bit value to `[INT_MIN, INT_MAX]` because the log fields are 32-bit.
- The money comparison (code 6510) is commented out; `dwLastExpMoneyCheckTime` is updated in every case.

### 13.2 CHECK\_EXPDATA

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_CHECK_EXPDATA` |
| Hex | `0x50320020` |
| Source | `src/network/protocol/smPacket.h:249` |
| Direction | Game server → client → data server (inner packet of `smTRANSCODE_SEND_DATASERVER`) |
| Period | At most every 60 seconds per player, while `spEXP_Out > 0` |

Purpose: each game server reports the total EXP it has granted to the player (`rsPLAYINFO::spEXP_Out`) to the data server, which uses the per-server totals when validating saved EXP.

**Struct** `TRANS_CHECK_EXPDATA` (`src/network/protocol/smPacket.h:2129`, `static_assert(sizeof(TRANS_CHECK_EXPDATA) == 32)`):

| Offset | Size | Field | Type | Meaning |
|---|---|---|---|---|
| 0 | 4 | `size` | `int` | 32 |
| 4 | 4 | `code` | `int` | `smTRANSCODE_CHECK_EXPDATA` |
| 8 | 4 | `ServerCode` | `int` | Sending game server's `rsServerConfig.ServerCode` (index 0..7) |
| 12 | 4 | `dwCodeKey` | `DWORD` | `dwPlayServTime & 0x3FFFFFFF` at send time |
| 16 | 8 | `ExpCode` | `std::uint64_t` | `(uint64(spEXP_Out) + 11223344) ^ GetCheckExpDataMask(dwCodeKey)` |
| 24 | 8 | `Protect` | `std::uint64_t` | `GetCheckExpDataProtect(ExpCode, dwCodeKey)` |

Helpers (inline in `smPacket.h`, all arithmetic unsigned 64-bit with `key = uint64(dwCodeKey)`):
```cpp
GetCheckExpDataMask(dwCodeKey)             = 0x55cc55cc33aa33aa ^ (key<<17) ^ (key>>8) ^ (key<<45)
GetCheckExpDataProtect(expCode, dwCodeKey) = (97531*expCode) ^ ((key<<21) ^ (key>>5) ^ (key<<50))
```

**Writer `rsSendGameServerExp()`** (`src/Server/OnSever.cpp:16275`, called for each active player from the game-server play loop at line 10370): when `spEXP_Out > 0` and more than 60 s have passed since `dwLastExpMoneyTransServer`, fills the struct as above and sends it with `rsSendDataServer()`, which wraps it in `TRANS_SEND_DATASERVER` (`code = smTRANSCODE_SEND_DATASERVER`, `size = inner size + 16`) to the player's client socket. The client's `smTRANSCODE_SEND_DATASERVER` handler (`src/network/dispatch/netplay.cpp:3226`) forwards the inner buffer to `smWsockDataServer`, using the inner packet's first `int` as the length. Both functions are compiled only under `_W_SERVER`; the `#else` branch (line 17229) provides stubs that return `TRUE`.

**Reader `rsRecvGameServerExp()`** (`src/Server/OnSever.cpp:16298`, data-server dispatch at line 23652):
1. Returns `FALSE` unless `size == sizeof(TRANS_CHECK_EXPDATA)` (32).
2. Returns `FALSE` unless `0 <= ServerCode < 8`.
3. Recomputes `protect = GetCheckExpDataProtect(ExpCode, dwCodeKey)` and decodes `exp = int64((ExpCode ^ GetCheckExpDataMask(dwCodeKey)) - 11223344)`.
4. If `Protect != protect`: writes hack log 7120 via `RecordHackLogFile()` with `LParam` = low 32 bits of `ExpCode`, `SParam` = low 32 bits of the expected `protect`, `EParam = ClampExpToInt(exp)`, and returns `FALSE`.
5. Otherwise stores `dwGameServerExp[ServerCode] = max(dwGameServerExp[ServerCode], exp)`. `rsPLAYINFO::dwGameServerExp[8]` is `std::int64_t[8]` (the `dw` prefix is historical).

The record-save validation (`rsRECORD_DBASE::RecvRecordDataFromClient()`, `src/persistence/characters/record.cpp`) sums the eight values as `std::uint64_t` (`tExp`) and compares the character's EXP gain since login against it (see [systems/record-replay.md](../systems/record-replay.md)).

### 13.3 In-Memory EXP/Life XOR Obfuscation

After processing an encoded packet, the client checks EXP and money anti-cheat state (`src/network/dispatch/netplay.cpp:4177-4207`). `addExp` is the `std::int64_t` amount accepted from a `TRANS_ADD_EXP` in this packet:

```cpp
if (addExp) {
    const std::int64_t gainedExp = static_cast<std::int64_t>(
        GetXorExp64(&lpCurPlayer->smCharInfo) - GetXorExp64(lpCharInfo_MsgBack));
    if (gainedExp > addExp) {
        memcpy(&lpCurPlayer->smCharInfo, lpCharInfo_MsgBack, sizeof(smCHAR_INFO));
        SaveGameData();
        lpCurPlayer->smCharInfo.Exp++;
    }
}
if (addMoney) {
    cnt = lpCurPlayer->smCharInfo.Money - lpCharInfo_MsgBack->Money;
    if (cnt >= addMoney) {
        if (addMoney >= 2000) SaveGameData();
    } else {
        lpCurPlayer->smCharInfo.Money = lpCharInfo_MsgBack->Money;
    }
    AddInvenMoney(addMoney);
}
```

The EXP comparison uses the full decoded 64-bit values (`Exp` and `Exp_High`), so awards above `INT_MAX` and gains crossing the 32-bit boundary compare correctly. When the gain exceeds the award, the restore + `Exp++` leaves `RefomCode` stale; the next `CheckCharForm()` fails, logs the CharForm mismatch diagnostic to `DemoViewer.log`, sends `SendSetHackUser(81)` and disconnects with `DisconnectServerCode = 4`.

`CodeXorExp` and `CodeXorExp_High` are per-player XOR keys applied to the in-memory `Exp` field, providing obfuscation against memory-editing tools.

---

## 14. Admin / GM Control

### 14.1 ADMINMODE

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_ADMINMODE` |
| Hex | `0x4847008C` |
| Source | `src/network/protocol/smPacket.h:36` |
| Direction | Client → All servers |
| Struct | `smTRANS_COMMAND` |

**Send function `SendAdminMode(DWORD AdminNum)`** (`src/network/dispatch/netplay.cpp:7617-7639`):
```
TransCommand.WParam = AdminNum
TransCommand.SParam = ServerHideMode
```
Sent to `smWsockDataServer`, `smWsockUserServer`, `smWsockExtendServer`, and `smWsockServer`.

An overloaded form `SendAdminMode(DWORD AdminNum, smWINSOCK *lpsmSock)` (`src/network/dispatch/netplay.cpp:7642-7654`) sends to a specific socket using `Send3()`.

### 14.2 ADMINMODE2

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_ADMINMODE2` |
| Hex | `0x5047108C` |
| Source | `src/network/protocol/smPacket.h:249` |
| Direction | Client → Data server only |

**Send function `SendAdminMode2(DWORD AdminNum)`** (`src/network/dispatch/netplay.cpp:7920-7935`):
```
TransCommand.WParam = AdminNum
TransCommand.LParam = 1
```

### 14.3 CHECK\_ADMINMODE

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_CHECK_ADMINMODE` |
| Hex | `0x503220A0` |
| Source | `src/network/protocol/smPacket.h:436` |

### 14.4 REC\_ADMIN\_COMMAND

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_REC_ADMIN_COMMAND` |
| Hex | `0x50322090` |
| Source | `src/network/protocol/smPacket.h:433` |

Client-side handlers for CHECK\_ADMINMODE and REC\_ADMIN\_COMMAND are UNVERIFIED in the analysed dispatch.

---

## 15. Process/IP Monitoring

### 15.1 PROCESSINFO

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_PROCESSINFO` |
| Hex | `0x484700E4` |
| Source | `src/network/protocol/smPacket.h:151` |

### 15.2 PROCESS\_TIMEMAX

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_PROCESS_TIMEMAX` |
| Hex | `0x50320500` |
| Source | `src/network/protocol/smPacket.h:352` |

Carries the maximum allowed process time. UNVERIFIED.

### 15.3 CHECKIP

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_CHECKIP` |
| Hex | `0x484700E7` |
| Source | `src/network/protocol/smPacket.h:153` |
| Direction | Client → Data server |
| Struct | `smTRANS_CHAR_COMMAND` (contains `szName` field) |

**Send function `SendCheckIP(int Code, smWINSOCK *lpsmSock)`** (`src/network/dispatch/netplay.cpp:7677-7689`):
```
TransCharCommand.WParam = Code
lstrcpy(TransCharCommand.szName, lpsmSock->szIPAddr)
→ smWsockDataServer->Send2(...)
```
Reports the IP address of a connected socket to the data server for validation.

### 15.4 NETWORK\_QUALITY

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_NETWORK_QUALITY` |
| Hex | `0x484700E0` |
| Source | `src/network/protocol/smPacket.h:150` |
| Direction | Client → All servers |
| Struct | `smTRANS_COMMAND` |

**Send function `SendNetworkQuality(DWORD NetworkQuality)`** (`src/network/dispatch/netplay.cpp:7657-7673`):
```
TransCommand.WParam = NetworkQuality
```
Sent to `smWsockUserServer`, `smWsockExtendServer`, and `smWsockServer` using `Send()` (unencrypted).

### 15.5 NSPRITE

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_NSPRITE` |
| Hex | `0x50320600` |
| Source | `src/network/protocol/smPacket.h:355` |

nSprite auxiliary program integration. UNVERIFIED.

### 15.6 USER\_ID

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_USER_ID` |
| Hex | `0x50322100` |
| Source | `src/network/protocol/smPacket.h:453` |

Process ID report. UNVERIFIED.

---

## 16. Server-to-Client Relay Packets

These opcodes carry an inner packet (another full packet header + payload) in a wrapper struct. The client's `RecvMessage()` extracts the inner payload and forwards it to the appropriate server socket.

### 16.1 Wrapper Struct (`src/network/protocol/smPacket.h:2236-2239`)

```cpp
struct TRANS_SEND_DATASERVER {
    int  size, code;
    char szBuff[1024];  // inner packet
};
```

### 16.2 SEND\_DATASERVER

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_SEND_DATASERVER` |
| Hex | `0x50320100` |
| Source | `src/network/protocol/smPacket.h:282` |
| Direction | Server (GameServer) → Client → DataServer |

**Client relay handler** (`src/network/dispatch/netplay.cpp:3308-3313`):
```cpp
if (smWsockDataServer)
    smWsockDataServer->Send2(szBuff, innerSize, TRUE);
```

### 16.3 SEND\_GAMESERVER

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_SEND_GAMESERVER` |
| Hex | `0x50320110` |
| Source | `src/network/protocol/smPacket.h:284` |

**Client relay handler** (`src/network/dispatch/netplay.cpp:3315-3326`): Forwards inner packet to `smWsockServer`, `smWsockUserServer` (if different), and `smWsockExtendServer` (if different).

### 16.4 SEND\_AREASERVER

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_SEND_AREASERVER` |
| Hex | `0x50320120` |
| Source | `src/network/protocol/smPacket.h:286` |

**Client relay handler** (`src/network/dispatch/netplay.cpp:3328-3336`): Forwards to area server socket (from `GetAreaServerSock()`); falls back to `smWsockServer` if no area server.

### 16.5 SEND\_AGAME\_SERVER

| Field | Value |
|---|---|
| Opcode constant | `smTRANSCODE_SEND_AGAME_SERVER` |
| Hex | `0x50320130` |
| Source | `src/network/protocol/smPacket.h:288` |

**Client relay handler** (`src/network/dispatch/netplay.cpp:3338-3389`): Updates premium item timers for THIRD\_EYES, EXPUP\_POTION, VAMPIRIC\_CUS, MANA\_RECHAR\_P, then forwards inner packet to area server and to `smWsockServer` (if different).

---

## 17. Billing and Time System

### 17.1 ExpGameTime Metering

The primary billing mechanism is metered play time. On player logout (`src/server/OnSever.cpp:1576`):
```cpp
bSql_GetExpGameTime(lpPlayInfo, lpPlayInfo->dwExpGameTime / 1000);
```
`dwExpGameTime` accumulates milliseconds of active play. The billing call converts to seconds and records via the SQL DLL (`PristonSQLDll.lib`).

The `BILLING_METER_RATE` define (`src/server/DllServer.cpp`) controls how billing is computed.

### 17.2 SQL DLL Logon struct fields (`src/server/DllServer.cpp`, `sLOG_SQLDATA`)

```
dwRecCode        // record type
szUserID[32]     // login ID
szCharName[32]   // character name
szRace[16]       // race
szOccupation[16] // job class
Occupation       // numeric job code
dwExpPoint       // experience points
INT64 Exp64      // 64-bit experience
Level            // character level
dwMoney          // currency
szIP[16]         // client IP
szGuid[128]      // login GUID
szGPCode[16]     // game-point billing code
time_t DisuseDay // account disable date
UsePeriod        // usage period in days
PC_RNo           // PC-bang (internet cafe) room number
Time             // session time in seconds
```

`LPFN_SQLLogon` function-pointer signature also includes `szPCRNo` (PC-bang room number) and `szGubunCode` (classification code).

### 17.3 Block Time

Field `rsPLAYINFO::BlockTime` (`src/network/protocol/smPacket.h:1262`):
- `BlockTime == 0` → not blocked.
- `BlockTime == 0x7FFFFFFF` → permanent 3-month ban (`src/server/OnSever.cpp:1546-1549`).

### 17.4 SOD\_RESULT / SOD\_RESULT2 (Shrine of the Damned ranking)

| Constant | Hex | Source |
|---|---|---|
| `smTRANSCODE_SOD_RESULT` | `0x50320900` | `src/network/protocol/smPacket.h:365` |
| `smTRANSCODE_SOD_RESULT2` | `0x50320901` | `src/network/protocol/smPacket.h:366` |

Direction: Server → Client.

**Client receive handlers** (`src/network/dispatch/netplay.cpp:3848-3856`):
```cpp
case smTRANSCODE_SOD_RESULT:
    cSinHelp.ShowSodRanking((TRANS_SOD_RESULT *)pData->Buff, 1);
    break;
case smTRANSCODE_SOD_RESULT2:
    cSinHelp.ShowSodRanking((TRANS_SOD_RESULT *)pData->Buff, 0);
    break;
```
`SOD_RESULT` = triggered automatically; `SOD_RESULT2` = triggered by NPC interaction (second parameter 0 vs 1).

**Struct** (`src/network/protocol/smPacket.h:2197-2210`):
```cpp
struct TRANS_SOD_RESULT {
    int   size, code;
    DWORD dwGameCode;
    DWORD dwGameTime;
    DWORD dwDisplayMode;
    short TeamRound[2];
    DWORD dwTemp[15];
    int   ResultCount;
    _SOD_RESULT Result[SOD_RESULT_MAX];
};
```

---

## 18. Server Internal System Codes (OnSever.cpp)

These are internal dispatch codes used by the server's own receive/connection logic (`src/server/OnSever.cpp`):

| Constant | Value | Meaning |
|---|---|---|
| `smTRANS_SYSCODE_CONNECT` | `0x1000` | New client connected |
| `smTRANS_SYSCODE_KILL_MONSTER` | `0x1100` | Monster kill event |
| `smTRANS_SYSCODE_NETSTATE` | `0x1200` | Network state update |
| `smTRANS_SYSCODE_NETSUCCESS` | `0x1250` | Network success confirmation |

---

## 19. Block Time and Login Validation Flow

On player connect (`src/server/OnSever.cpp`, near ExpGameTime logout code):
1. `lpPlayInfo->BlockTime` is loaded from the database.
2. If `BlockTime == 0x7FFFFFFF`, the player is on a 3-month ban; connection is refused.
3. Otherwise `dwExpGameTime` starts accumulating.

On logout:
1. `bSql_GetExpGameTime()` writes the play duration.
2. `rsSendCloseClient()` sends `smTRANSCODE_CLOSECLIENT` to the client.

---

## 20. All Opcodes Quick-Reference

| Opcode Name | Hex Value | Direction | Category |
|---|---|---|---|
| `smTRANSCODE_VERSION` | `0x4847008A` | S→C | Version/handshake |
| `smTRANSCODE_CHECK_NETSTATE` | `0x4847008B` | C→S | Heartbeat |
| `smTRANSCODE_ADMINMODE` | `0x4847008C` | C→S | Admin |
| `smTRANSCODE_CHECK_NETSTATE2` | `0x4847008E` | C→S | Heartbeat |
| `smTRANSCODE_CHECK_NETSTATE3` | `0x4847008F` | C→S | Heartbeat |
| `smTRANSCODE_CHECK_NETSTATE4` | `0x48470090` | C→S | Heartbeat |
| `smTRANSCODE_CHECK_NETSTATE5` | `0x48470091` | C→S | Heartbeat |
| `smTRANSCODE_SET_BLACKLIST` | `0x48470033` | C→DS | Hack report |
| `smTRANSCODE_SET_ITEMCOPYLIST` | `0x48470034` | C→DS | Hack report |
| `smTRANSCODE_FINDCRACK` | `0x48470036` | C→DS | Crack detection |
| `smTRANSCODE_MODULE_WARNIG` | `0x48470037` | UNVERIFIED | Anti-cheat |
| `smTRANSCODE_FINDCRACK2` | `0x48470046` | C→GS | Crack detection |
| `smTRANSCODE_SERVER_INFO` | `0x484700C0` | S→C | Config |
| `smTRANSCODE_NETWORK_QUALITY` | `0x484700E0` | C→S | Monitoring |
| `smTRANSCODE_PROCESSINFO` | `0x484700E4` | UNVERIFIED | Monitoring |
| `smTRANSCODE_CLOSECLIENT` | `0x484700E6` | S→C | Kick |
| `smTRANSCODE_CHECKIP` | `0x484700E7` | C→DS | Monitoring |
| `smTRANSCODE_SAVECLIENT` | `0x484700E8` | S→C | Save/disconnect |
| `smTRANSCODE_FUNCERROR` | `0x48478200` | S→C | Code integrity |
| `smTRANSCODE_FUNCTION_MEM2` | `0x48478300` | S↔C | Dynamic shellcode |
| `smTRANSCODE_SET_BLACKLIST2` | `0x48478400` | C→DS | Hack report |
| `smTRANSCODE_SET_BLACKLIST3` | `0x48478500` | C→DS | Hack report |
| `smTRANSCODE_BAD_PLAYER` | `0x48478600` | S→C | Anti-cheat |
| `smTRANSCODE_FIX_ATTACK` | `0x48478700` | S→C | Anti-cheat |
| `smTRANSCODE_DEAD_PLAYER` | `0x48478800` | S→C | Anti-cheat |
| `smTRANSCODE_CLIENT_ERROR` | `0x48478900` | UNVERIFIED | Error |
| `smTRANSCODE_INVEN_ERR_ITEM` | `0x48478910` | UNVERIFIED | Inventory integrity |
| `smTRANSCODE_INVEN_ERR_MONEY` | `0x48478920` | UNVERIFIED | Inventory integrity |
| `smTRANSCODE_INVEN_POSITION` | `0x48478930` | UNVERIFIED | Inventory integrity |
| `smTRANSCODE_INVEN_POSITION2` | `0x48478931` | UNVERIFIED | Inventory integrity |
| `smTRANSCODE_ENCODE_PACKET` | `0x80010000` | Both | Cipher layer |
| `smTRANSCODE_ENCODE_PACKET2` | `0x90010000` | Both | Cipher layer (disabled) |
| `smTRANSCODE_ADMINMODE2` | `0x5047108C` | C→DS | Admin |
| `smTRANSCODE_CHECK_NETSTATE20` | `0x5047008E` | C→DS | Heartbeat |
| `smTRANSCODE_CHECK_EXPMONEY` | `0x50320010` | C→S | EXP/money audit |
| `smTRANSCODE_CHECK_EXPDATA` | `0x50320020` | Game server → client → data server | Game-server EXP total report (`TRANS_CHECK_EXPDATA`) |
| `smTRANSCODE_SEND_DATASERVER` | `0x50320100` | S→C→DS | Relay |
| `smTRANSCODE_SEND_GAMESERVER` | `0x50320110` | S→C→GS | Relay |
| `smTRANSCODE_SEND_AREASERVER` | `0x50320120` | S→C→AS | Relay |
| `smTRANSCODE_SEND_AGAME_SERVER` | `0x50320130` | S→C→AS+GS | Relay |
| `smTRANSCODE_CLIENT_FUNCPOS` | `0x50320400` | C→S | Code integrity |
| `smTRANSCODE_GETCLIENT_FUNCPOS` | `0x50320410` | S→C | Code integrity |
| `smTRANSCODE_FUNCTION_MEM` | `0x50320420` | S→C | Dynamic shellcode |
| `smTRANSCODE_FUNCTON_RESULT` | `0x50320430` | C→S | Code integrity |
| `smTRANSCODE_PROCESS_TIMEMAX` | `0x50320500` | UNVERIFIED | Monitoring |
| `smTRANSCODE_NSPRITE` | `0x50320600` | UNVERIFIED | Monitoring |
| `smTRANSCODE_NPROTECT` | `0x50320700` | S→C | nProtect |
| `smTRANSCODE_GAMEGUARD_AUTH` | `0x50320710` | S→C | nProtect/GameGuard |
| `smTRANSCODE_SOD_RESULT` | `0x50320900` | S→C | Billing/event |
| `smTRANSCODE_SOD_RESULT2` | `0x50320901` | S→C | Billing/event |
| `smTRANSCODE_HACKTRAP` | `0x50320A90` | S→C | Anti-cheat |
| `smTRANSCODE_WARNING_CLIENT` | `0x50322060` | S→C | Warning |
| `smTRANSCODE_WARNING_SKILL` | `0x50322080` | S→C | Warning |
| `smTRANSCODE_REC_ADMIN_COMMAND` | `0x50322090` | UNVERIFIED | Admin |
| `smTRANSCODE_CHECK_ADMINMODE` | `0x503220A0` | UNVERIFIED | Admin |
| `smTRANSCODE_USER_ID` | `0x50322100` | UNVERIFIED | Monitoring |
| `smTRANSCODE_WARNING_BLINK_ATT` | `0x50321010` | UNVERIFIED | Warning |
| `smTRANSCODE_DAMAGE_ENCODE_MEM` | `0x50322F00` | S→C | Dynamic shellcode |
| `smTRANSCODE_DAMAGE_ENCODE_MEM2` | `0x50322EC0` | S→C | Dynamic shellcode |
| `smTRANSCODE_PACKET_DYNFUNC` | `0x50323000` | S→C | Dynamic encode install |
| `smTRANSCODE_XTRAP_PACKET` | `0x48470300` | Both | XTrap |
| `smTRANSCODE_XIGNCODE_PACKET` | `0x48470400` | Both | XignCode |
| `smTRANSCODE_XIGNCODE_START` | `0x48470500` | Both | XignCode |

**Abbreviations** – S=GameServer, C=Client, DS=DataServer, GS=GameServer, AS=AreaServer.

---

## 21. Port Constants (`src/network/transport/smwsock.h`)

| Constant | Value | Usage |
|---|---|---|
| `TCP_GAMEPORT` | `8180` | Client UDP/TCP game communications |
| `TCP_SERVPORT` (Korean) | `10003` (release) / `10009` (test) | Login server port |
| `TCP_SERVPORT` (Chinese) | `10004` | Login server port |
| `TCP_SERVPORT` (Taiwan) | `10005` | Login server port |
| `TCP_SERVPORT` (Japanese) | `10006` | Login server port |
| `TCP_SERVPORT` (English/Philippine) | `10010` | Login server port |
| `TCP_SERVPORT` (English/other) | `10009` | Login server port |
| `TCP_SERVPORT` (Vietnam) | `10011` | Login server port |
| `TCP_SERVPORT` (Brazil) | `10012` | Login server port |
| `TCP_SERVPORT` (Argentina) | `10014` | Login server port |
| `TCP_SERVPORT` (Thai) | `10008` | Login server port |
