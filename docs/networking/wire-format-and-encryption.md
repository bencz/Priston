# Wire Format, Framing & Encryption

> **This document is the transport-layer reference for the Priston Tale Classic protocol.**
> All other packet-level documents cross-reference this one.
>
> Cross-links:
> - [protocol-packets.md](protocol-packets.md) — per-opcode packet reference
> - [client-netplay.md](client-netplay.md) — client-side dispatch and send helpers
> - [server-architecture.md](server-architecture.md) — server process architecture
> - Opcode index: see [protocol-packets.md § Opcode Reference Table](protocol-packets.md#opcode-reference-table)

---

## 1. Overview

Priston Tale Classic uses a **raw, length-prefixed, non-framed TCP stream** over Winsock 1.1.  
Every logical message is a flat C struct whose first two `int` (32-bit LE) fields are always
`{ size, code }`.  A message is complete once `size` bytes have been received; there are no
record separators, magic bytes, or sequence numbers at the transport layer.

An optional **per-session XOR stream cipher** (`ENCODE_PACKET` / `ENCODE_PACKET2`) is
applied on top of the raw struct bytes for sensitive operations.  Anti-replay protection
(rolling send-counter check) prevents packet duplication attacks.

---

## 2. Connection Model

### 2.1 Socket Class

The socket layer is encapsulated in `smWINSOCK` (`src/shared/smwsock.h:142`).  The process maintains a
flat array:

```c
smWINSOCK  smWSock[CONNECTMAX];          // src/shared/smwsock.cpp:97
```

| Compilation target | `CONNECTMAX` value | Defined in |
|---|---|---|
| Client (`game.exe`) | `64` | `src/shared/smwsock.h:82` |
| Server, game/area | `1024` | `src/shared/smwsock.h:75` |
| Server, data server | `4096` | `src/shared/smwsock.h:71` |

### 2.2 Client Connection Topology

The client opens up to **four named logical connections**, all pointing into `smWSock[]`.
They may share the same physical `smWINSOCK` slot when server IPs/ports are identical.

| Pointer | Role | Default port |
|---|---|---|
| `smWsockServer` | Main game server — NPC, monsters, items | `TCP_SERVPORT` (10003 KR, see §2.3) |
| `smWsockDataServer` | Data/record server — character save/load | Same as above unless `szDataServerIP` differs |
| `smWsockUserServer` | User/player server — player-list, position sync | Same as above unless `szUserServerIP` differs |
| `smWsockExtendServer` | Extended / overflow area server | Same as above unless `szExtendServerIP` differs |

Declared in `src/shared/netplay.h:6–8` / `src/shared/netplay.cpp:182–185`.  
Set up in `ConnectServer_Main()` at `src/shared/netplay.cpp:528`.

When any of the secondary pointers equals `smWsockServer`, the client reuses the same physical
TCP connection (only one socket is actually open).  The full separate-socket variant is used
for multi-zone (area server) deployments.

### 2.3 Port Numbers

All ports are defined in `src/shared/smwsock.h:13–61`:

| Language | Game port | Data/login port |
|---|---|---|
| Korean | `TCP_GAMEPORT = 8180` (client bind) | `10003` (game server), `10009` (test) |
| Chinese | 8180 | `10004` |
| Taiwan | 8180 | `10005` |
| Japanese | 8180 | `10006` |
| English (non-PH) | 8180 | `10009` |
| English (Philippines) | 8180 | `10010` |
| Vietnamese | 8180 | `10011` |
| Brazilian | 8180 | `10012` |
| Argentine | 8180 | `10014` |
| Thai | 8180 | `10008` |

### 2.4 Server-Side Accept Model

The server calls `InitBindSock(port)` (`src/shared/smwsock.cpp:2430`) which creates the listen socket,
calls `bind()` then `listen(MAX_PENDING_CONNECTS=32)` and registers `WSAAsyncSelect` for
`FD_ACCEPT`.  On accept, `WSAMessage_Accept()` (`src/shared/smwsock.cpp:2323`) finds a free
`smWSock[]` slot and calls `smWINSOCK::mesAccept()` (`src/shared/smwsock.cpp:1162`), which:

1. Calls `accept()`.
2. Registers the new socket for `FD_READ | FD_WRITE | FD_CLOSE` via `WSAAsyncSelect`.
3. Sets receive buffer = send buffer = `65536` bytes via `setsockopt(SO_RCVBUF / SO_SNDBUF)`.
4. Initialises encryption counters (`EncPacketSendCount = 0x0010`, `EncPacketRecvCount = 0`).
5. Calls `ConnectPlayer(MyPoint)` → ultimately `Serv_ConnectPlayer()` (`src/server/OnSever.cpp:26050`).

---

## 3. Packet Header Layout

Every packet, encrypted or not, begins with exactly **8 bytes**:

```
Offset  Type  Field  Meaning
------  ----  -----  -------
0       int   size   Total byte length of this packet INCLUDING these 8 bytes.
4       int   code   smTRANSCODE_* opcode (32-bit LE). High 16 bits encode the namespace.
```

Both fields are native `int` (32-bit little-endian; the game is Windows x86 only).

Evidence: dispatch reads `IPData[0]` (size) and `IPData[1]` (code) where
`IPData = (DWORD *)(SockInfo->Buff)` — `src/shared/netplay.cpp:1525–1526`,
`src/server/OnSever.cpp:20975`.

The log format `"Recv %x %d\r\n", IPData[1], IPData[0]` (`src/shared/netplay.cpp:1530`) confirms
field order.

**There is no framing byte, transport-layer sequence number, or transport checksum.**
Any checksums live inside individual struct payloads.

### 3.1 Maximum Sizes

| Constant | Value | Source |
|---|---|---|
| `smSOCKBUFF_SIZE` | `8192` | `src/shared/smwsock.h:99` |
| `smTHREADSOCK::Buff` size | `8192 + 256 = 8448` bytes | `src/shared/smwsock.h:124` |
| `TRANS_BUFF_SIZE` | `4096` | `src/shared/smPacket.h:498` |

Packets larger than `smSOCKBUFF_SIZE` are rejected by the recv thread (see §5).

---

## 4. Opcode Numbering Scheme (`smTRANSCODE_*`)

All opcodes are 32-bit hex constants defined in `src/shared/smPacket.h:14–496`.

### 4.1 Namespace / High-16-Bit Groupings

| High 16 bits | Range example | Namespace |
|---|---|---|
| `0x3800` | `0x38000000` | OpenLive billing handshake |
| `0x4840` | `0x48400000` | System broadcast |
| `0x4847` | `0x48470000–0x4847FFFF` | Core game protocol (connection, chat, movement, combat, items) |
| `0x4848` | `0x48480000–` | Trade recording |
| `0x5032` | `0x50320000–0x503220FF` | Anti-cheat, data-server commands, area-server, extended game |
| `0x5047` | `0x50470000–` | Admin/extended server commands |
| `0x8001` | `0x80010000` | `smTRANSCODE_ENCODE_PACKET` — cipher packet marker |
| `0x9001` | `0x90010000` | `smTRANSCODE_ENCODE_PACKET2` — cipher packet marker (v2) |

### 4.2 Special Cipher Opcodes

Two 32-bit constants serve as cipher-envelope identifiers, not real game opcodes:

```c
#define smTRANSCODE_ENCODE_PACKET   0x80010000   // src/shared/smPacket.h:214
#define smTRANSCODE_ENCODE_PACKET2  0x90010000   // src/shared/smPacket.h:215
// Also defined locally in smwsock.cpp:
#define smTRANSCODE_ENCODE_PACKET   0x80010000   // src/shared/smwsock.cpp:46
```

When a received packet's `code & 0xFFFF0000` equals one of these values, the packet is an
**encrypted envelope** (see §6).

### 4.3 Low-16-Bit Sub-Index

Within each namespace, the low 16 bits form a sub-index.  Examples from `0x4847`:

| Low 16 | Opcode | Purpose |
|---|---|---|
| `0x0010` | `smTRANSCODE_PLAYDATA1` | Player movement frame 1 |
| `0x0020` | `smTRANSCODE_PLAYERINFO` | Full character info push |
| `0x0030` | `smTRANSCODE_ATTACKDATA` | Attack data from server |
| `0x1000` | `smTRANSCODE_IPLIST` | Server IP list |
| `0x1001` | `smTRANSCODE_CHATMESSAGE` | Chat message |
| `0x8000`+ | `smTRANSCODE_EFFECT_*` | Status effect packets |

---

## 5. Framing and Stream Reassembly

### 5.1 Threading Model

Each active `smWINSOCK` has a dedicated **receive thread** and **send thread**.

**Mode 1 — Per-socket threads** (`smTransThreadMode == 0`, default client mode)

Created by `smWINSOCK::CreateTransThread(TRANSMODE_DUAL)` (`src/shared/smwsock.cpp:1977`):

```c
hRecvThread = CreateThread(..., smWinsockRecvThreadProc, &smRecvState, ...);
hSendThread = CreateThread(..., smWinsockSendThreadProc, &smSendState, ...);
// Both set to THREAD_PRIORITY_ABOVE_NORMAL
```

The receive thread (`smWinsockRecvThreadProc`, `src/shared/smwsock.cpp:1706`) stays alive for the
lifetime of the connection, suspending itself (`SuspendThread`) when no data is available and
resuming when `FD_READ` fires `smRecvState.NewData++` and `ResumeThread(hRecvThread)`.

**Mode 2 — Shared thread pool** (`smTransThreadMode != 0`, server mode)

`InitTransThread()` (`src/shared/smwsock.cpp:689`) creates a pool:

| Pool | Count (server) | Count (client) |
|---|---|---|
| Send threads | `TRANS_THREAD_SEND_MAX = 400` | `30` |
| Recv threads | `TRANS_THREAD_RECV_MAX = 200` | `10` |

Threads are assigned from the pool to sockets via `RecvThreadRoute()` / `SendThreadRoute()`,
or queued in `smWaitRecvSocketQue[1024]` / `smWaitSendSocketQue[1024]` when the pool is full.

### 5.2 Receive Loop — Stream Reassembly

The receive thread (`smWinsockRecvThreadProc`, `src/shared/smwsock.cpp:1706`) implements a simple
length-prefix reassembly loop:

```
local buffer: szBuff[smSOCKBUFF_SIZE]   (8192 bytes)
BuffCnt = 0    (bytes accumulated)
RecvLen = 0    (expected total length of current message)
RecvCode = 0   (opcode of current message)

loop:
  if NewData == 0: SuspendThread (wait for FD_READ)

  len = recv(Sock, szBuff+BuffCnt, smSOCKBUFF_SIZE-BuffCnt, 0)

  if BuffCnt < 8 AND (BuffCnt+len) >= 8:
      RecvLen  = ((int*)szBuff)[0]    // read size field
      RecvCode = ((int*)szBuff)[1]    // read code field

  BuffCnt += len

  while BuffCnt >= RecvLen AND RecvLen > 0:
      copy RecvLen bytes to SockInfo->Buff
      SockInfo->RecvLen  = RecvLen
      SockInfo->RecvCode = RecvCode
      SockInfo->Sucess   = TRUE
      SendMessage(hMsgWnd, SWM_RECVSUCCESS, SockInfo, 0)

      // handle pipelining: if more data follows
      if BuffCnt > RecvLen:
          shift remaining bytes to front of szBuff
          read new RecvLen/RecvCode from first 8 bytes
      else:
          RecvLen = 0; BuffCnt = 0
```

Evidence: `src/shared/smwsock.cpp:1797–1887`.

### 5.3 Overflow / Error Handling

```c
// src/shared/smwsock.cpp:392-412 (transThread variant)
if ( BuffCnt > smSOCKBUFF_SIZE || RecvLen < 0 || RecvLen > smSOCKBUFF_SIZE ) {
    CloseSocket();   // disconnect the client
}
```

An incoming `size` field that is negative, zero, or greater than `smSOCKBUFF_SIZE (8192)`
causes an immediate disconnect. The attacker cannot inject oversized packets.

### 5.4 Send Buffering

The send path uses a per-connection **send queue** (`PACKET_SEND_QUE_MAX = 1024` server /
`256` client) defined in `src/shared/smwsock.cpp:55–67`.  `PushPacketSendQue()` /
`PopSendPacketQue()` are guarded by `cPacketQueSection` (critical section).

`smWINSOCK::Send()` (`src/shared/smwsock.cpp:1524`) takes the fast path if `smSendState.Sucess==TRUE`
(previous send complete), otherwise falls through to `PushPacketSendQue` (if `ImpMode=1`).

### 5.5 Socket Buffers

```c
// server accept path — src/shared/smwsock.cpp:1229-1232
sockBufferSize = 65536;
setsockopt(sock, SOL_SOCKET, SO_RCVBUF, &sockBufferSize, ...);
setsockopt(sock, SOL_SOCKET, SO_SNDBUF, &sockBufferSize, ...);

// client connect path — src/shared/smwsock.cpp:1373-1380
sockBufferSizeRecv = 16384;
sockBufferSizeSend = 32768;
```

### 5.6 Dispatch: SWM_RECVSUCCESS → RecvPlayData

When a complete packet is copied to `SockInfo->Buff`, the recv thread sends
`WM_USER+11` (`SWM_RECVSUCCESS`) to the message window (`hMsgWnd`).  The window procedure
at `src/client/Winmain.cpp:1073` handles it:

```c
case SWM_RECVSUCCESS:
    RecvPlayData( (smTHREADSOCK *)wParam );
    break;
```

`RecvPlayData()` (`src/shared/netplay.cpp:4454` per strings-line-number) dispatches to the
appropriate handler or to the server's `RecvMessage()` depending on `ServerMode`.

---

## 6. Encryption — XOR Stream Cipher

### 6.1 Design

The cipher is an asymmetric **chained-XOR stream cipher** applied to packet payloads
(bytes 4 onward; the plaintext `size` field is visible, but `code` field through end-of-payload
are obfuscated).  It is NOT applied to every packet — only to packets sent via
`smWINSOCK::Send2()` or `smWINSOCK::Send3()`.

There are **two cipher variants**:

| Variant | Sender function | Envelope opcode (high 16) | Decode function |
|---|---|---|---|
| v1 (`EncodePacket`) | `Send3()` | `0x80010000` | `DecodePacket()` |
| v2 (`EncodePacket2`) | `Send2()` | `0x80010000` OR per-session `dwEncPacketCode` | `DecodePacket2()` |

`Send2()` is the standard path; `Send3()` uses the original v1 code.

In the current `_W_SERVER` build, both `Send2()` and `Send3()` return immediately without
encrypting (the `#ifdef __W_SERVER` guard routes them to plain `Send()`):

```c
int smWINSOCK::Send2( char *SendData , int len , int ImpMode ) {
#ifdef __W_SERVER    // NOTE: double underscore — server build skips encryption
    return Send( SendData , len , ImpMode );
```

So **server→client packets are sent unencrypted**; **client→server packets that the client
sends via `Send2()` ARE encrypted** (the `#ifdef __W_SERVER` is absent in the client build).

> **Note:** `_W_SERVER` (single underscore) is the server compilation flag, but `Send2()` uses
> `__W_SERVER` (double underscore).  In the released Classic source the double-underscore
> variant is never defined, so `Send2()` always encrypts in both builds as compiled.
> `UNVERIFIED` — verify which symbol is actually defined in the build scripts.

### 6.2 Key Derivation (both variants)

Before encoding, the key is derived:

```c
// src/shared/smwsock.cpp:1601-1602  (Send2 path)
dwKey  = ((acc_sin.sin_addr.S_un.S_addr) << 8) & 0xFFFF;
// acc_sin.sin_addr.S_un.S_addr is the 32-bit peer IP in network byte order.
// Left-shift by 8, mask to 16 bits → bits [15:8] = low byte of the IP address.
dwKey |= rand() % 255;   // random [0..254] fills bits [7:0]
```

For v2 (`Send2` / `EncodePacket2`):

```c
dwKey |= dwEncPacketCode;   // smwsock.cpp:1612; dwEncPacketCode = 0x80010000 at init
// EncodePacket2 itself also ORs smTRANSCODE_ENCODE_PACKET internally at smwsock.cpp:2737
```

For v1 (`Send3` / `EncodePacket`):

```c
dwKey |= smTRANSCODE_ENCODE_PACKET;   // src/shared/smwsock.cpp:1644
```

`EncPacketSendCount` (starts at `0x0010`, increments each encrypted send) provides the
rolling counter / packet sequence number embedded in the envelope.

### 6.3 Encrypted Packet Wire Layout

An encrypted packet is **8 bytes longer** than its plaintext equivalent:

```
Offset  Size  Field          Content
------  ----  -----          -------
0       4     enc_size       = (plaintext_size + 8)  [plaintext]
4       4     checksum_key   = (dwKey & 0xFFFF0000) | wTotal
                               high 16 = key fragment
                               low  16 = byte-sum of plaintext payload bytes [4..plaintext_size)
8       4     sKey           = (dwKey << 16) | (PacketCnt & 0xFFFF)
                               high 16 = dwKey
                               low  16 = EncPacketSendCount (packet counter)
12      ...   ciphertext     XOR-chained bytes corresponding to plaintext[4..size)
              (note: plaintext[0..3] = size field is NOT encrypted,
               but shifted to position 0 above; original offset 4 onward is encrypted)
```

The cipher **skips the original `size` field** (plaintext bytes 0–3) — those are replaced by
`enc_size` at position 0.  Everything from plaintext byte 4 onward is encrypted and placed
starting at offset 12.  The decrypted packet has the same `size`/`code` layout as any
unencrypted packet.

Evidence: `src/shared/smwsock.cpp:2636–2674` (`EncodePacket`), `src/shared/smwsock.cpp:2728–2763` (`EncodePacket2`).

### 6.4 `EncodePacket` Algorithm (v1)

```c
// src/shared/smwsock.cpp:2636-2674
int EncodePacket( DWORD dwKey, DWORD PacketCnt, BYTE *lpPacket, BYTE *lpEncBuff )
{
    DWORD sKey = (dwKey << 16) | (PacketCnt & 0xFFFF);

    int len = ((int*)lpPacket)[0];            // plaintext total size
    ((int*)lpEncBuff)[0] = len + 8;           // encrypted total size (8-byte overhead)
    ((int*)lpEncBuff)[2] = sKey;              // sKey at offset 8

    DWORD rKey = (sKey >> 4) + len;           // rolling key seed
    BYTE  bNear = (BYTE)(PacketCnt + dwKey);  // XOR chaining byte
    WORD  wTotal = 0;

    for ( int cnt = 4; cnt < len; cnt++ ) {   // encrypt bytes [4..len)
        wTotal += lpPacket[cnt];
        BYTE ch = lpPacket[cnt] ^ (BYTE)rKey ^ bNear;
        lpEncBuff[cnt + 8] = ch;              // ciphertext at offset +8
        rKey += cnt * (cnt >> 1);             // non-linear key advance
#ifdef _PACKET_PASS_XOR
        bNear = ch ^ _PACKET_PASS_XOR;        // chaining with static XOR
#else
        bNear = ch;                           // chaining without static XOR
#endif
    }

    ((int*)lpEncBuff)[1] = (dwKey & 0xFFFF0000) | wTotal;   // checksum_key at offset 4
}
```

### 6.5 `DecodePacket` Algorithm (v1)

```c
// src/shared/smwsock.cpp:2677-2722
DWORD DecodePacket( BYTE *lpPacket, BYTE *lpDecBuff )
{
    int len = ((int*)lpPacket)[0] - 8;        // decrypt: subtract 8-byte overhead
    DWORD sKey = ((int*)lpPacket)[2];         // read sKey from offset 8

    DWORD dwKey     = sKey >> 16;
    DWORD PacketCnt = sKey & 0xFFFF;

    DWORD rKey = (sKey >> 4) + len;
    BYTE  bNear = (BYTE)(PacketCnt + dwKey);
    WORD  wTotal = 0;

    ((int*)lpDecBuff)[0] = len;               // restore plaintext size

    for ( int cnt = 4; cnt < len; cnt++ ) {
        BYTE ch  = lpPacket[cnt + 8];         // read ciphertext
        BYTE ch2 = ch;
        ch ^= (BYTE)rKey ^ bNear;
        lpDecBuff[cnt] = ch;                  // write plaintext
        rKey += cnt * (cnt >> 1);
#ifdef _PACKET_PASS_XOR
        bNear = ch2 ^ _PACKET_PASS_XOR;
#else
        bNear = ch2;
#endif
        wTotal += ch;
    }

    // Checksum validation
    if ( (((int*)lpPacket)[1] & 0xFFFF) != wTotal )
        return NULL;   // checksum fail → reject packet

    return sKey;       // success: return session key
}
```

**Checksum failure causes the packet to be silently dropped** (returns `NULL`, which causes
`RecvMessage` to `return FALSE` / `goto quit`).

### 6.6 `EncodePacket2` / `DecodePacket2` (v2)

Identical to v1 except:

1. `dwKey` has `smTRANSCODE_ENCODE_PACKET (0x80010000)` ORed in before use (`src/shared/smwsock.cpp:2737`).
2. The chaining byte uses a **per-session XOR constant** `bEncXor` / `bDecXor` instead of
   the compile-time `_PACKET_PASS_XOR`:

```c
// EncodePacket2 — src/shared/smwsock.cpp:2728-2763
bNear = ch ^ bEncXor;    // per-session XOR, not static _PACKET_PASS_XOR

// DecodePacket2 — src/shared/smwsock.cpp:2766-2807
bNear = ch2 ^ bDecXor;
```

The per-session XOR bytes are stored in `smWINSOCK`:

```c
BYTE bEncXor;  // send-side chaining XOR  — src/shared/smwsock.h:199
BYTE bDecXor;  // recv-side chaining XOR  — src/shared/smwsock.h:200
```

Initialised at connection time (`src/shared/smwsock.cpp:1214–1220`):

```c
#ifdef _PACKET_PASS_XOR
    bEncXor = _PACKET_PASS_XOR;
    bDecXor = _PACKET_PASS_XOR;
#else
    bEncXor = 0;
    bDecXor = 0;
#endif
```

`_PACKET_PASS_XOR` is **not defined** in the current `src/shared/NetType.h` (only commented-out
references at `src/shared/smwsock.cpp:2861`).  In the commented-out `zEncodePacket`/`zDecodePacket`
inline ASM blob at `src/shared/smwsock.cpp:2859`, the constant would have been `0x33`.  In the
production build, `bEncXor = 0` — the v2 chaining byte simplifies to `bNear = ch ^ 0 = ch`.

The server-side per-session key (`dwDecPacketCode`) is separate and set after login via
`rsProcessSafePacket()` in `src/server/Svr_Damge.cpp`.

### 6.7 Dynamic Encode (DRZ-commented-out path)

`Send2()` contains a hook for a dynamic per-session encode function pointer
(`fnEncodePacket`/`fnDecodePacket`) loaded from the compiled-in x86 machine-code blob:

```c
// src/shared/smwsock.cpp:1604-1615
fnEncodePacket = NULL;   // DRZ_EDIT — dynamic encode disabled in this build
if ( fnEncodePacket )
    fnEncodePacket( dwKey, EncPacketSendCount, ... );
else {
    dwKey |= dwEncPacketCode;
    EncodePacket2( dwKey, EncPacketSendCount, ..., bEncXor );
}
```

The function-pointer slots and the 336-byte (`ENC_PACKET_ASM_SIZE = 0x150`) x86 blob are
declared in `src/shared/smwsock.h:322–337` and the blob itself at `src/shared/smwsock.cpp:2826–2857`.
The blob implements the same `EncodePacket2`/`DecodePacket2` algorithm as inline machine
code, with the `_PACKET_PASS_XOR=0x33` constant hardcoded at offset `0x74` (encode) and
`0x11A` (decode) — `src/shared/smwsock.h:330,333`.

`_USE_DYNAMIC_ENCODE` is commented out in `src/shared/NetType.h:21`; this path is **inactive**.

---

## 7. Per-Session Cipher State

Each `smWINSOCK` tracks cipher state:

| Field | Type | Meaning | Source |
|---|---|---|---|
| `dwEncPacketCode` | `DWORD` | Base opcode marker for encrypted packets. Initialised to `smTRANSCODE_ENCODE_PACKET (0x80010000)`. | `src/shared/smwsock.h:198` |
| `bEncXor` | `BYTE` | Per-session send-side chaining XOR constant. `0` unless `_PACKET_PASS_XOR` is defined. | `src/shared/smwsock.h:199` |
| `bDecXor` | `BYTE` | Per-session recv-side chaining XOR constant. | `src/shared/smwsock.h:200` |
| `EncPacketSendCount` | `int` | Rolling counter of encrypted packets sent. Starts at `0x0010`. Incremented per `Send2()`/`Send3()` call. | `src/shared/smwsock.h:177` |
| `EncPacketRecvCount` | `int` | Maximum encrypted packet counter seen on receive side. | `src/shared/smwsock.h:178` |
| `EncRecvPackets[16]` | `int[]` | Ring buffer of last 16 received packet counters for anti-replay. | `src/shared/smwsock.h:180` |
| `EncRecvPacketCnt` | `int` | Write pointer into `EncRecvPackets[]`. | `src/shared/smwsock.h:181` |

Server-side, `rsPLAYINFO::dwDecPacketCode` holds the custom per-session high-16-bit code
set by `rsProcessSafePacket()` after successful login — see `src/server/Svr_Damge.cpp`.

---

## 8. Anti-Replay and Packet-Counter Validation

On receive (`DecodePacket` returns `sKey`):

```c
// Client: src/shared/netplay.cpp:1594-1605
cnt = dwDataKey & 0xFFFF;   // low 16 = EncPacketSendCount from sender

// Duplicate check (ring-buffer of last 16 counters)
if ( pData->smMySock->CheckEncRecvPacket(cnt) == TRUE )
    return FALSE;   // drop duplicate

// Too-old check
if ( cnt < (pData->smMySock->EncPacketRecvCount - ENC_PACKET_REC_MAX) )
    return FALSE;   // drop very old packet

pData->smMySock->PushEncRecvPacket(cnt);  // register counter
```

The same logic runs on the server at `src/server/OnSever.cpp:21021–21032`.

`ENC_PACKET_REC_MAX = 16` (`src/shared/smwsock.h:139`), `ENC_PACKET_REC_MASK = 15`.

---

## 9. Per-Packet Rate Limiting (Server)

The server also imposes a **packet-rate limit** per connection at the top of `RecvMessage()`:

```c
// src/server/OnSever.cpp:20980-20998
if ( !lpPlayInfo->SystemLine && (dwTime - lpPlayInfo->dwPacketAttackTime) > 5000 ) {
    if ( lpPlayInfo->dwPacketAttackCount > 251 ) {
        // > 251 packets in 5 seconds → log and disconnect
        DisconnectUser( lpPlayInfo->lpsmSock );
        goto quit;
    }
    lpPlayInfo->dwPacketAttackCount = 0;
    lpPlayInfo->dwPacketAttackTime  = dwTime;
} else {
    lpPlayInfo->dwPacketAttackCount++;
}
```

Exempted for `lpPlayInfo->SystemLine` (server-to-server connections).

---

## 10. Dispatch Flow — Client

```
Network OS event (FD_READ)
  → smWINSOCK::mesReceve(FD_READ)              src/shared/smwsock.cpp:1468
      → smRecvState.NewData++
      → ResumeThread(hRecvThread)
          → smWinsockRecvThreadProc             src/shared/smwsock.cpp:1706
              → recv() loop (reassembly §5.2)
              → SendMessage(hMsgWnd, SWM_RECVSUCCESS, SockInfo, 0)
                  → WndProc case SWM_RECVSUCCESS  src/client/Winmain.cpp:1073
                      → RecvPlayData(SockInfo)    src/shared/netplay.cpp:6032
                          → rsMainServer.RecvMessage(pData)   src/shared/netplay.cpp:6078
                              → rsTRANS_SERVER::RecvMessage() src/shared/netplay.cpp:1482
                                  → decrypt if ENCODE_PACKET (§6)
                                  → switch(IPData[1]) — big opcode dispatch
```

When loading is in progress (`MessageLoading == TRUE`), most opcodes are **queued**:

```c
// src/shared/netplay.cpp:1552-1568
RecvDataQue[cnt] = new smTHREADSOCK;
memcpy(RecvDataQue[cnt], pData, sizeof(smTHREADSOCK));
RecvDataQuePush++;
```

The queue (`RECV_DATA_QUE_COUNT = 64`) is drained by `rsTRANS_SERVER::RecvMessageQue()`
(`src/shared/netplay.cpp:1447`) called each game tick.

Opcodes `smTRANSCODE_ATTACKDATA2`, `smTRANSCODE_ATTACKDATA`, `smTRANSCODE_PLAYDATA1–3`,
`smTRANSCODE_TRANSPLAYDATA`, `smTRANSCODE_PLAYDATAGROUP`, `smTRANSCODE_PLAYITEM` are
**silently dropped** during loading (`src/shared/netplay.cpp:1540–1548`).

---

## 11. Dispatch Flow — Server

```
Network OS event (FD_READ)
  → smWINSOCK::mesReceve(FD_READ)              src/shared/smwsock.cpp:1487
      → RecvThreadRoute(MyPoint)               src/shared/smwsock.cpp:1038
          → smTransRecvThreadProc              src/shared/smwsock.cpp:245
              → recv() loop (reassembly §5.2)
              → SendMessage(hMsgWnd, SWM_RECVSUCCESS, SockInfo, 0)
                  → WndProc case SWM_RECVSUCCESS
                      → RecvMessage(SockInfo)  src/server/OnSever.cpp:20927
                          → EnterCriticalSection(&cSerSection)
                          → rate-limit check (§9)
                          → decrypt if ENCODE_PACKET / dwDecPacketCode (§6)
                          → anti-replay check (§8)
                          → switch(dwTransCode) — big opcode dispatch
                          → LeaveCriticalSection / goto quit
```

`lpsmSock->ExtData1` is cast to `rsPLAYINFO *` to look up per-player state
(`src/server/OnSever.cpp:20974`).

---

## 12. Critical Sections

| Section variable | Guards | Source |
|---|---|---|
| `cTransSection` | Thread-pool assignment queues and `TimeOut` flag modifications | `src/shared/smwsock.cpp:37` |
| `cSocketSection` | `smWSock[]` array access during connect/disconnect and `WaitReadMessage` checks | `src/shared/smwsock.cpp:38` |
| `cPacketQueSection` | `PacketSendQue[]` push/pop | `src/shared/smwsock.cpp:39` |
| `cSendingSection` | `smWINSOCK::Send()` when writing `smSendState.Buff` | `src/shared/smwsock.cpp:40` |
| `cSerSection` | Server-side `RecvMessage()` body | `src/server/OnSever.cpp:20971` |
| `cSection` | Client-side `rsTRANS_SERVER::RecvMessage()` and player list | `src/shared/netplay.cpp:1455` |

---

## 13. NetType.h Feature Flags

All flags are in `src/shared/NetType.h`:

| Flag | Status | Effect |
|---|---|---|
| `_NEW_ITEM_FORMCODE_` | **defined** | Enables new item authentication form-code |
| `_NEW_ITEM_FORMCODE2` | **defined** | Complex crypto item auth (CN/EN servers) |
| `_NEW_ITEM_FORMCODE3` | **defined** | Additional hybrid item auth (TH/JP) |
| `_WINMODE_DEBUG` | **defined** | Enables `_DEBUG_SOCKET`, extra logging |
| `_DEBUG_SOCKET` | **defined** (via `_WINMODE_DEBUG`) | Chat-buffer and log debug output in send/recv threads |
| `USE_NEW_SQLFUNCTIONS` | **defined** | Server uses new SQL function set |
| `USE_NEW_FEATURES` | **defined** | Enables miscellaneous new server features |
| `_USE_DYNAMIC_ENCODE` | **NOT defined** (commented out) | Would enable ASM cipher blob; currently inactive |
| `_PACKET_PASS_XOR` | **NOT defined** | Static XOR chaining constant; when undefined `bEncXor = 0` and bNear chains without XOR |
| `_SERVER_MODE_OLD` | **NOT defined** (commented out) | Old server mode |

---

## 14. Send Paths Summary

| Function | Encrypts? | Used for |
|---|---|---|
| `smWINSOCK::Send()` | No | Raw unencrypted send; server→client packets, simple C→S packets |
| `smWINSOCK::Send2()` | Yes (v2 `EncodePacket2`) | Standard encrypted client→server path; most game packets |
| `smWINSOCK::Send3()` | Yes (v1 `EncodePacket`) | Legacy encrypted path |

The `ImpMode` parameter (1 = important) causes a failed send to be queued in
`PacketSendQue[]` for retry rather than dropped.

---

## 15. Decode Detection on Receive

Both client and server detect encrypted packets using the same high-16-bit mask check:

```c
// Client — src/shared/netplay.cpp:1572-1573
dwEncCode = (IPData[1] & 0xFFFF0000);
if ( dwEncCode == smTRANSCODE_ENCODE_PACKET || dwEncCode == smTRANSCODE_ENCODE_PACKET2 )

// Server — src/server/OnSever.cpp:21000-21004
dwPacketCode = (IPData[1] & 0xFFFF0000);
if ( dwPacketCode == smTRANSCODE_ENCODE_PACKET
  || (lpPlayInfo && dwPacketCode == lpPlayInfo->dwDecPacketCode) )
```

The server's additional check against `lpPlayInfo->dwDecPacketCode` supports a
**per-session custom cipher marker** set after login; `rsCompareSafePacket()` at
`src/server/Svr_Damge.cpp` auto-detects the key when no code is yet installed.

---

## 16. Reconnection

`smWINSOCK::ReconnectSock()` (`src/shared/smwsock.cpp:1252`) closes and reopens the socket with the
stored `szIPAddr`/`dwPort`, then resets all counters (same as `ConnectSock`).  The send
queue is cleared via `ClearPacketSendQue(this)`.

---

## 17. Stale Thread Detection

`CheckLostTransThread()` (`src/shared/smwsock.cpp:916`) is called periodically to detect threads
that have been assigned a socket but have not accessed it within `TRANS_LOST_TIME = 15000 ms`.
Detected sockets are closed.  Also detects sleeping threads whose assigned socket no longer
matches (`ThreadRoute != sock->lpsmRecvRoute`), and resumes them with `TimeOut = TRUE` to
force a clean abort.

---

## 18. Quick Reference

### Encrypted Packet Layout (bytes)

```
[ 0.. 3]  enc_size  = plaintext_size + 8  (int, LE)
[ 4.. 7]  (dwKey & 0xFFFF0000) | wTotal   (checksum_key, int, LE)
[ 8..11]  sKey = (dwKey<<16) | PacketCnt  (session key compound, int, LE)
[12..enc_size-1]  ciphertext of plaintext[4..plaintext_size-1]
```

### Plaintext Packet Layout (bytes)

```
[ 0.. 3]  size   total bytes including header  (int, LE)
[ 4.. 7]  code   smTRANSCODE_* opcode          (int, LE)
[ 8..size-1]  payload  (struct-specific fields)
```

### Cipher Key Derivation

```
dwKey  = ((peer_IP_LE << 8) & 0xFFFF) | (rand() % 255)
dwKey |= smTRANSCODE_ENCODE_PACKET   (0x80010000)
sKey   = (dwKey << 16) | (EncPacketSendCount & 0xFFFF)
rKey   = (sKey >> 4) + plaintext_size
bNear  = (BYTE)(EncPacketSendCount + dwKey)
// Per byte i in [4..size):
ciphertext[i] = plaintext[i] ^ (BYTE)rKey ^ bNear
rKey          += i * (i >> 1)
bNear          = ciphertext[i] ^ bEncXor    // bEncXor=0 in current build
```
