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

Priston Tale Classic uses **application-level, length-prefixed framing over TCP**.
The transport implementation is `smWINSOCK`; Windows socket operations and the
non-Windows platform compatibility layer expose the same legacy event model.
The first eight bytes are a signed 32-bit little-endian total length and a
32-bit opcode. A message is complete once that many bytes have been accumulated.
TCP read boundaries are not packet boundaries: a read may contain a partial
header, a partial payload, or several complete messages.

Many payloads are C/C++ structures, but this is not permission to serialize arbitrary
native objects. The supported CMake targets are 64-bit; fixed-width fields and
explicit codecs preserve selected historical 32-bit boundaries. In particular,
character-record serialization is specified in
[record-replay.md](../systems/record-replay.md#canonical-character-record-abi-and-codec).

An optional **per-socket XOR stream cipher** (`ENCODE_PACKET`) is
applied on top of packet bytes for selected operations. A rolling-counter check
rejects recent duplicates and sufficiently old counters. This is legacy obfuscation,
not authenticated encryption, and must not be described as a general replay or
integrity guarantee.

---

## 2. Connection Model

### 2.1 Socket Class

The socket layer is encapsulated in `smWINSOCK` (`src/network/transport/smwsock.h`).  The process maintains a
flat array:

```c
smWINSOCK  smWSock[CONNECTMAX];          // src/network/transport/smwsock.cpp
```

| Compilation target | `CONNECTMAX` value | Defined in |
|---|---|---|
| Client (`game.exe`) | `64` | `src/network/transport/smwsock.h` |
| Server, game/area | `1024` | `src/network/transport/smwsock.h` |
| Server, data server | `4096` | `src/network/transport/smwsock.h` |

### 2.2 Client Connection Topology

The client opens up to **four named logical connections**, all pointing into `smWSock[]`.
They may share the same physical `smWINSOCK` slot when server IPs/ports are identical.

| Pointer | Role | Default port |
|---|---|---|
| `smWsockServer` | Main game server — NPC, monsters, items | `TCP_SERVPORT` (10003 KR, see §2.3) |
| `smWsockDataServer` | Data/record server — character save/load | Same as above unless `szDataServerIP` differs |
| `smWsockUserServer` | User/player server — player-list, position sync | Same as above unless `szUserServerIP` differs |
| `smWsockExtendServer` | Extended / overflow area server | Same as above unless `szExtendServerIP` differs |

Declared in `src/network/dispatch/netplay.h` / `src/network/dispatch/netplay.cpp`.
Set up in `ConnectServer_Main()` at `src/network/dispatch/netplay.cpp`.

When any of the secondary pointers equals `smWsockServer`, the client reuses the same physical
TCP connection (only one socket is actually open).  The full separate-socket variant is used
for multi-zone (area server) deployments.

### 2.3 Port Numbers

Both ports are unconditional defines in `src/network/transport/smwsock.h`:

| Macro | Value | Use |
|---|---|---|
| `TCP_GAMEPORT` | 8180 | Client bind / player-to-player connections |
| `TCP_SERVPORT` | 10009 | Default game/data/login server port |

### 2.4 Server-Side Accept Model

The server calls `InitBindSock(port)` (`src/network/transport/smwsock.cpp`) which creates the listen socket,
calls `bind()` then `listen(MAX_PENDING_CONNECTS=32)` and registers for `FD_ACCEPT` messages
(`smSelectSocketMessages`, the transport's only call of the deprecated `WSAAsyncSelect`: the transport is built on its
window messages).  On accept, `WSAMessage_Accept()` (`src/network/transport/smwsock.cpp`) finds a free
`smWSock[]` slot and calls `smWINSOCK::mesAccept()` (`src/network/transport/smwsock.cpp`), which:

1. Calls `accept()`.
2. Registers the new socket for `FD_READ | FD_WRITE | FD_CLOSE` via `smSelectSocketMessages`, and keeps the peer's
   address as text (`Priston::Platform::FormatIPv4`).

IPv4 addresses go through `platform/Network.h`: `ParseIPv4` (dotted decimal, `inet_pton`), `IPv4AddressOrNone`
(`inet_addr`'s answer for the callers that test `INADDR_NONE`), `FormatIPv4` (`inet_ntop` into the caller's buffer)
and `ResolveIPv4` (`getaddrinfo`; an empty name is this machine). They replace `inet_addr`, `inet_ntoa` and
`gethostbyname`, whose results lived in buffers the socket library shares; `ConvStrIP` and `smGetMyIp` return a
buffer of their thread (`thread_local`). `platform-ipv4` checks parsing, refusals, formatting, resolution and eight
threads formatting at once.
3. Sets receive buffer = send buffer = `65536` bytes via `setsockopt(SO_RCVBUF / SO_SNDBUF)` and
   `TCP_NODELAY` (`SetNoDelay`), so small packets leave without Nagle's coalescing delay.
4. Initialises encryption counters (`EncPacketSendCount = 0x0010`, `EncPacketRecvCount = 0`).
5. Calls `ConnectPlayer(MyPoint)` → ultimately `Serv_ConnectPlayer()` (`src/Server/OnSever.cpp`).

---

## 3. Packet Header Layout

Every packet, encrypted or not, begins with exactly **8 bytes**:

```
Offset  Type  Field  Meaning
------  ----  -----  -------
0       int   size   Total byte length of this packet INCLUDING these 8 bytes.
4       int   code   smTRANSCODE_* opcode (32-bit LE). High 16 bits encode the namespace.
```

The wire widths remain four bytes on 64-bit builds. `ReadWireFrameHeader()` copies
into `std::int32_t` and `std::uint32_t` and statically requires a 32-bit dispatcher
`int`; it does not cast the stream to an array of native pointers. No byte-order
conversion is performed by this helper, so the supported stream interpretation
is little-endian.

Evidence: dispatch reads `IPData[0]` (size) and `IPData[1]` (code) where
`IPData = (DWORD *)(SockInfo->Buff)` — `src/network/dispatch/netplay.cpp`,
`src/Server/OnSever.cpp`.

The log format `"Recv %x %d\r\n", IPData[1], IPData[0]` (`src/network/dispatch/netplay.cpp`) confirms
field order.

**There is no framing byte, transport-layer sequence number, or transport checksum.**
Any checksums live inside individual struct payloads.

### 3.1 Maximum Sizes

| Constant | Value | Source |
|---|---|---|
| `smSOCKBUFF_SIZE` | `8192` | `src/network/transport/smwsock.h` |
| `smTHREADSOCK::Buff` size | `8192 + 256 = 8448` bytes | `src/network/transport/smwsock.h` |
| `TRANS_BUFF_SIZE` | `4096` | `src/network/protocol/smPacket.h` |

Packets larger than `smSOCKBUFF_SIZE` are rejected by the recv thread (see §5).

---

## 4. Opcode Numbering Scheme (`smTRANSCODE_*`)

All opcodes are 32-bit hex constants defined in `src/network/protocol/smPacket.h`.

### 4.1 Namespace / High-16-Bit Groupings

| High 16 bits | Range example | Namespace |
|---|---|---|
| `0x4840` | `0x48400000` | System broadcast |
| `0x4847` | `0x48470000–0x4847FFFF` | Core game protocol (connection, chat, movement, combat, items) |
| `0x4848` | `0x48480000–` | Trade recording |
| `0x5032` | `0x50320000–0x503220FF` | Anti-cheat, data-server commands, area-server, extended game |
| `0x5047` | `0x50470000–` | Admin/extended server commands |
| `0x8001` | `0x80010000` | `smTRANSCODE_ENCODE_PACKET` — cipher packet marker |
| `0x9001` | `0x90010000` | `smTRANSCODE_ENCODE_PACKET2` — reserved cipher marker, not used by the current client/server |

### 4.2 Special Cipher Opcodes

Two 32-bit constants serve as cipher-envelope identifiers, not real game opcodes:

```c
#define smTRANSCODE_ENCODE_PACKET   0x80010000   // src/network/protocol/smPacket.h
#define smTRANSCODE_ENCODE_PACKET2  0x90010000   // src/network/protocol/smPacket.h (reserved, unused)
// Also defined locally in smwsock.cpp:
#define smTRANSCODE_ENCODE_PACKET   0x80010000   // src/network/transport/smwsock.cpp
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

The implementation supports either per-socket threads or a shared thread pool;
the runtime `smTransThreadMode` selects the routing path.

**Mode 1 — Per-socket threads** (`smTransThreadMode == 0`, default client mode)

Created by `smWINSOCK::CreateTransThread(TRANSMODE_DUAL)` (`src/network/transport/smwsock.cpp`):

```c
hRecvThread = CreateThread(..., smWinsockRecvThreadProc, &smRecvState, ...);
hSendThread = CreateThread(..., smWinsockSendThreadProc, &smSendState, ...);
// Both set to THREAD_PRIORITY_ABOVE_NORMAL
```

The receive thread (`smWinsockRecvThreadProc`, `src/network/transport/smwsock.cpp`) stays alive for the
lifetime of the connection, sleeping when no data is available and waking when `FD_READ` fires
`smRecvState.NewData++` and wakes it; it also wakes on its own every 50 ms (`kReceiveRecheck`) and reads
whatever `FIONREAD` reports, since after one `FD_READ` none follows until the next `recv` and a socket buffer left
full got none.

The transport's threads (both modes) sleep on a signal of their own (`SleepWorker` / `WakeWorker`: a mutex, a
condition variable and a flag, named by what the thread serves: a pool route, or a socket's send or receive state).
A wake that comes before the sleep is kept. They used `SuspendThread` / `ResumeThread`, and a `ResumeThread` on a
thread that had marked itself asleep but not yet suspended was lost, leaving its data for the 800 ms check
(`smCheckWaitMessage`); the transport tests saw sockets stall that way under bursts. A wake with nothing to do sends
the thread back to sleep without touching the send slot. The signals are never destroyed: the pool's threads wait on
them until the process ends.

**Mode 2 — Shared thread pool** (`smTransThreadMode != 0`, server mode)

`InitTransThread()` (`src/network/transport/smwsock.cpp`) creates a pool:

| Pool | Count (server) | Count (client) |
|---|---|---|
| Send threads | `TRANS_THREAD_SEND_MAX = 400` | `30` |
| Recv threads | `TRANS_THREAD_RECV_MAX = 200` | `10` |

Threads are assigned from the pool to sockets via `RecvThreadRoute()` / `SendThreadRoute()`,
or queued in `smWaitRecvSocketQue[]` / `smWaitSendSocketQue[]` when the pool is full.
Each wait array contains 1024 entries in the server build and 512 in the client
build (`TRANS_WAIT_QUE_MAX`), independently of the packet-send queue capacity.

### 5.2 Receive Loop — Stream Reassembly

The receive thread (`smWinsockRecvThreadProc`, `src/network/transport/smwsock.cpp`) implements a simple
length-prefix reassembly loop:

```
local buffer: szBuff[smSOCKBUFF_SIZE]   (8192 bytes)
BuffCnt = 0    (bytes accumulated)
RecvLen = 0    (expected total length of current message)
RecvCode = 0   (opcode of current message)

loop:
  if NewData == 0: sleep (until FD_READ wakes it, or 50 ms)

  len = recv(Sock, szBuff+BuffCnt, smSOCKBUFF_SIZE-BuffCnt, 0)

  if BuffCnt < 8 AND (BuffCnt+len) >= 8:
      ReadWireFrameHeader(szBuff, BuffCnt+len, RecvLen, RecvCode)
      // invalid size sets RecvLen = -1; incomplete headers are not read

  BuffCnt += len

  while BuffCnt >= RecvLen AND RecvLen > 0:
      QueueReceived(SockInfo, szBuff, RecvLen, RecvCode)   // see 5.6

      // handle pipelining: if more data follows
      if BuffCnt > RecvLen:
          shift remaining bytes to front of szBuff
          if at least 8 bytes remain:
              ReadWireFrameHeader(szBuff, remaining, RecvLen, RecvCode)
          else:
              RecvLen = 0; RecvCode = 0; wait for more bytes
      else:
          RecvLen = 0; BuffCnt = 0
```

Evidence: `src/network/transport/smwsock.cpp`.

### 5.3 Overflow / Error Handling

```c
// src/network/transport/smwsock.cpp (transThread variant)
if ( BuffCnt > smSOCKBUFF_SIZE || RecvLen < 0 || RecvLen > smSOCKBUFF_SIZE ) {
    CloseSocket();   // disconnect the client
}
```

The header helper accepts only `8 <= size <= 8192`; negative values, zero,
and lengths 1 through 7 are invalid as well. It sets `frameSize = -1` on an
invalid complete header. Fewer than eight available bytes return false without
reading either field. The surrounding loop handles invalid lengths through its
error path. In the per-socket variant it increments the receive-error count,
sets `WaitReadMessage = -1`, posts an `FD_CLOSE` event, and exits the worker;
the owner thread performs the regular disconnect/session cleanup. Do not replace
that contract in documentation with a synchronous worker-side socket destruction.

After dispatch, remaining bytes are moved to the front of the accumulation
buffer. A trailing fragment shorter than eight bytes is retained without parsing
a speculative header. The helper validates the outer length only: it does not
validate opcodes, nested array counts, strings, or encrypted-envelope minimum size.
Those require separate checks at the relevant decoder/handler boundary.

### 5.4 Send Buffering

Each socket has one send buffer (`smSendState`, 8192 bytes) and, behind it, a queue of its own packets
(`smWINSOCK::PendingSends`, whole packets in order, at most 256 KB; `PacketSendQueCnt` counts them).
`smWINSOCK::Send()` (`src/network/transport/smwsock.cpp`) rejects a null buffer, a non-positive length, a length over
8192 or a zero socket. Under `cSendingSection` it copies the packet into the send buffer and starts it when the buffer
is free and nothing is queued; otherwise an important packet (`ImpMode != 0`) joins the queue, and one that is not is
refused, as before. A full queue refuses the packet and counts `SendPacketErrorCount`. When a send thread has sent the
whole buffer, `SucessPacketSending` (`StartPendingSends`) takes the queued packets, whole and in order, as many as fit
in the buffer, and starts sending them in one `send`; with nothing queued the buffer becomes free. The decision is
taken under the same lock as `Send`'s, so packets leave in the order they were asked for. (The former process-wide
queue of 1,024 slots, shared by every connection and searched slot by slot, let a newer packet take the free buffer
before an older queued one, and sent each packet alone.) A send thread with part of a buffer left, the socket buffer
being full, keeps trying every millisecond instead of sleeping until another `Send` or the 800 ms check woke it.
Success means accepted into the send buffer or queue, not received by the peer. In the transport tests the server's
2,400 packets of 16 to 1,924 bytes leave in about 340 sends and the client's 1,600 in about 215; each burst stays under
the 256 KB a socket queues, past which `Send` refuses by design.

### 5.5 Socket Buffers

```c
// server accept path — src/network/transport/smwsock.cpp
sockBufferSize = 65536;
setsockopt(sock, SOL_SOCKET, SO_RCVBUF, &sockBufferSize, ...);
setsockopt(sock, SOL_SOCKET, SO_SNDBUF, &sockBufferSize, ...);

// client connect path — src/network/transport/smwsock.cpp
sockBufferSizeRecv = 16384;
sockBufferSizeSend = 32768;

// both paths
SetNoDelay(sock);   // setsockopt(IPPROTO_TCP, TCP_NODELAY, 1)
```

### 5.6 Dispatch: the Receive Queue → RecvPlayData / RecvMessage

A receive thread hands each complete packet to the receive queue (`QueueReceived`: the socket, its
`ConnectionSerial`, the code and a copy of the bytes) and posts `WM_USER+11` (`SWM_RECVSUCCESS`) to the message window
(`hMsgWnd`) when the queue was empty; it then goes on reading instead of waiting, as `SendMessage` made it, for the
main thread to handle the packet. The window procedure drains the queue (`smDispatchReceived`), every packet in the
order it arrived:

```c
case SWM_RECVSUCCESS:
    smDispatchReceived( RecvPlayData );    // the server: a RecvMessage wrapper that times each message
    break;
```

For each packet whose socket is still the connection it came from (non-zero socket, same `ConnectionSerial`), the
socket's receive state is filled as the threads used to fill it (`Buff`, `RecvLen`, `RecvCode`, `BuffCnt` = the packet's
length, `Sucess`) and the handler runs; a packet of a connection that closed or was reused is dropped. `RecvMessage`
bounds an encrypted packet's decoded size by `BuffCnt`. A handler that pumps messages finds the outer drain still
running, which keeps the arrival order. A connection's `FD_CLOSE` drains the queue first, so the packets that arrived
before the close are handled while it is open. `RecvPlayData()` (`src/network/dispatch/netplay.cpp`) dispatches to the
appropriate handler or to the server's `RecvMessage()` depending on `ServerMode`.

`transport-server` (`PristonServerItemUseTests --transport-server`: the server's pooled threads, `Serv_ConnectPlayer`
and the real accept path, with 16 raw TCP clients over loopback) and `transport-client` (`PristonCompanionSkillTests
--transport-client`: one thread pair a socket, 8 connections from `smConnectSock` to a raw peer) send a few thousand
packets of mixed sizes each way and require every one in order and whole, the receive state as described, and the
bursts sent in fewer sends than packets; the server test also checks a busy socket's queue stops at 256 KB and refuses
a packet that is not important.

---

## 6. Encryption — XOR Stream Cipher

### 6.1 Design

The cipher is a **chained-XOR byte transform** applied to packet payloads
(bytes 4 onward; the plaintext `size` field is visible, but `code` field through end-of-payload
are obfuscated).  It is NOT applied to every packet — only to packets sent via
`smWINSOCK::Send2()` or `smWINSOCK::Send3()`.

There are **two cipher variants**:

| Variant | Sender function | Envelope opcode (high 16) | Decode function |
|---|---|---|---|
| v1 (`EncodePacket`) | `Send3()` | `0x80010000` | `DecodePacket()` |
| v2 (`EncodePacket2`) | `Send2()` | `0x80010000` (`dwEncPacketCode`) | `DecodePacket()` |

`Send2()` is the standard path; `Send3()` uses the original v1 code.

Both functions contain a bypass guarded by **`__W_SERVER` (two underscores)**:

```c
#ifdef __W_SERVER
    return Send(SendData, len, ImpMode);
#else
    // optional encoding path
#endif
```

The active CMake server target defines `_W_SERVER` (one underscore), not
`__W_SERVER`; the checked source/build definitions do not define the latter.
Therefore the ordinary server build does **not** take this bypass merely
because it is a server. Encryption depends on the selected send function and
length; many server call sites use plain `Send()`. Do not infer a global
server-to-client encryption policy from the target name.

For both wrappers, `len < 8192 - 16` selects encoding. Thus the largest
encoded input length accepted by this branch is 8175, producing 8183 bytes;
lengths 8176 through 8192 are passed to plain `Send()`. The eight-byte
envelope overhead is not the same as the wrapper's sixteen-byte threshold.
On successful acceptance by `Send()`, and only then, the wrapper increments
`EncPacketSendCount`. A rejected send does not consume the counter.

The encoder reads its loop bound from the first four input bytes, while the
wrapper forwards `len + 8`. The caller must supply a non-null valid packet,
`packet.size == len`, and sufficient input storage. The wrapper does not
independently establish these preconditions before calling the encoder.

### 6.2 Key Derivation (both variants)

Before encoding, the key is derived:

```c
// src/network/transport/smwsock.cpp  (Send2 path)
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
dwKey |= smTRANSCODE_ENCODE_PACKET;   // src/network/transport/smwsock.cpp
```

`EncPacketSendCount` (starts at `0x0010`, increments each encrypted send) provides the
rolling counter / packet sequence number embedded in the envelope. Increment occurs
only when the underlying send/queue accepts the encoded bytes.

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

Evidence: `src/network/transport/smwsock.cpp` (`EncodePacket`), `src/network/transport/smwsock.cpp` (`EncodePacket2`).

### 6.4 `EncodePacket` Algorithm (v1)

```c
// src/network/transport/smwsock.cpp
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
// src/network/transport/smwsock.cpp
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

1. `dwKey` has `smTRANSCODE_ENCODE_PACKET (0x80010000)` ORed in before use (`src/network/transport/smwsock.cpp`).
2. The chaining byte uses a **per-session XOR constant** `bEncXor` / `bDecXor` instead of
   the compile-time `_PACKET_PASS_XOR`:

```c
// EncodePacket2 — src/network/transport/smwsock.cpp
bNear = ch ^ bEncXor;    // per-session XOR, not static _PACKET_PASS_XOR

// DecodePacket2 — src/network/transport/smwsock.cpp
bNear = ch2 ^ bDecXor;
```

The per-session XOR bytes are stored in `smWINSOCK`:

```c
BYTE bEncXor;  // send-side chaining XOR  — src/network/transport/smwsock.h
BYTE bDecXor;  // recv-side chaining XOR  — src/network/transport/smwsock.h
```

Initialised at connection time (`src/network/transport/smwsock.cpp`):

```c
#ifdef _PACKET_PASS_XOR
    bEncXor = _PACKET_PASS_XOR;
    bDecXor = _PACKET_PASS_XOR;
#else
    bEncXor = 0;
    bDecXor = 0;
#endif
```

The macro is defined unconditionally as **0xED** in `src/Language/language.h`,
which smwsock.h includes. Its absence from NetType.h does **not** mean the macro
is undefined. Both initial bEncXor and bDecXor are therefore 0xED on client and
server, and v1 also uses that compile-time chaining byte. The `#else` branch
(XOR bytes 0) is not compiled. Nothing changes the XOR bytes after connect, so
`EncodePacket2` output equals `EncodePacket` output and the server decodes `Send2()`
traffic with `DecodePacket()`. The commented-out ASM example's 0x33 constant is not
evidence for current compiled initialization.

### 6.7 No server-supplied encoders

`Send2()` always calls `EncodePacket2` with the socket's `dwEncPacketCode` and `bEncXor`:

```c
// src/network/transport/smwsock.cpp
dwKey |= dwEncPacketCode;
EncodePacket2( dwKey, EncPacketSendCount, ..., bEncXor );
```

The former dynamic-encode path (`_USE_DYNAMIC_ENCODE`, `fnEncodePacket`/`fnDecodePacket`,
the `smwsock_EncodePacket_AsmCode` x86 blob and the per-player `ENCODE_PACKET2` key) was
removed: executing code received from the network is a remote-code-execution risk, the
32-bit blobs cannot run in the 64-bit client (and heap memory is not executable), and the
keys came from formulas the client binary already contains. Integrity comes from
server-side validation.

---

## 7. Per-Session Cipher State

Each `smWINSOCK` tracks cipher state:

| Field | Type | Meaning | Source |
|---|---|---|---|
| `dwEncPacketCode` | `DWORD` | Base opcode marker for encrypted packets. Initialised to `smTRANSCODE_ENCODE_PACKET (0x80010000)`. | `src/network/transport/smwsock.h` |
| `bEncXor` | `BYTE` | Per-session send-side chaining XOR constant. Initially `_PACKET_PASS_XOR` (0xED). | `src/network/transport/smwsock.h` |
| `bDecXor` | `BYTE` | Per-session recv-side chaining XOR constant. | `src/network/transport/smwsock.h` |
| `EncPacketSendCount` | `int` | Rolling counter of encrypted packets sent. Starts at `0x0010`. Incremented after successful acceptance of an encoded `Send2()`/`Send3()` submission. | `src/network/transport/smwsock.h` |
| `EncPacketRecvCount` | `int` | Maximum encrypted packet counter seen on receive side. | `src/network/transport/smwsock.h` |
| `EncRecvPackets[16]` | `int[]` | Ring buffer of last 16 received packet counters for anti-replay. | `src/network/transport/smwsock.h` |
| `EncRecvPacketCnt` | `int` | Write pointer into `EncRecvPackets[]`. | `src/network/transport/smwsock.h` |

The server uses the same per-socket state; `rsPLAYINFO` holds no cipher key.

---

## 8. Anti-Replay and Packet-Counter Validation

On receive (`DecodePacket` returns `sKey`):

```c
// Client: src/network/dispatch/netplay.cpp
cnt = dwDataKey & 0xFFFF;   // low 16 = EncPacketSendCount from sender

// Duplicate check (ring-buffer of last 16 counters)
if ( pData->smMySock->CheckEncRecvPacket(cnt) == TRUE )
    return FALSE;   // drop duplicate

// Too-old check
if ( cnt < (pData->smMySock->EncPacketRecvCount - ENC_PACKET_REC_MAX) )
    return FALSE;   // drop very old packet

pData->smMySock->PushEncRecvPacket(cnt);  // register counter
```

The same logic runs on the server in `RecvMessage()` in `src/Server/OnSever.cpp`.

`PushEncRecvPacket()` stores the counter at `EncRecvPacketCnt & 15` and only
raises `EncPacketRecvCount`; it does not implement modular 16-bit ordering.
The envelope carries only the low 16 bits of the send counter. Consequently,
wrap from 65535 to 0 is not automatically recognized as a new sequence epoch by
this comparison. Connection initialization resets the state; do not promise
unlimited wrap-safe replay handling within a long-lived connection.

`ENC_PACKET_REC_MAX = 16` (`src/network/transport/smwsock.h`), `ENC_PACKET_REC_MASK = 15`.

---

## 9. Per-Packet Rate Limiting (Server)

The server also imposes a **packet-rate limit** per connection at the top of `RecvMessage()`:

```c
// src/Server/OnSever.cpp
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

The disconnect check is exempted for `lpPlayInfo->SystemLine`
(server-to-server connections). This is a sampled counter, not a sliding-window
limiter: the first packet observing elapsed time **greater than** 5000 ms tests
the previous count, then resets it to zero and advances the timestamp. That
triggering packet is not counted by the `else` increment. A count of exactly
251 does not satisfy `> 251`. The `else` branch also increments system-line
counters even though those connections bypass the disconnect condition.

---

## 10. Dispatch Flow — Client

```
Network OS event (FD_READ)
  → smWINSOCK::mesReceve(FD_READ)              src/network/transport/smwsock.cpp
      → smRecvState.NewData++
      → WakeWorker(&smRecvState)
          → smWinsockRecvThreadProc             src/network/transport/smwsock.cpp
              → recv() loop (reassembly §5.2)
              → QueueReceived → PostMessage(hMsgWnd, SWM_RECVSUCCESS) when the queue was empty
                  → WndProc case SWM_RECVSUCCESS  src/app/WinMain.cpp
                      → smDispatchReceived(RecvPlayData)  (§5.6)
                      → RecvPlayData(SockInfo)    src/network/dispatch/netplay.cpp
                          → rsMainServer.RecvMessage(pData)   src/network/dispatch/netplay.cpp
                              → rsTRANS_SERVER::RecvMessage() src/network/dispatch/netplay.cpp
                                  → decrypt if ENCODE_PACKET (§6)
                                  → switch(IPData[1]) — big opcode dispatch
```

Packets are handled as they are drained; the queue that deferred most opcodes while the client loaded, and dropped
the movement and attack ones, was removed with the reentrant message pump (L6).

---

## 11. Dispatch Flow — Server

```
Network OS event (FD_READ)
  → smWINSOCK::mesReceve(FD_READ)              src/network/transport/smwsock.cpp
      → RecvThreadRoute(MyPoint)               src/network/transport/smwsock.cpp
          → smTransRecvThreadProc              src/network/transport/smwsock.cpp
              → recv() loop (reassembly §5.2)
              → QueueReceived → PostMessage(hMsgWnd, SWM_RECVSUCCESS) when the queue was empty
                  → WndProc case SWM_RECVSUCCESS
                      → smDispatchReceived (§5.6), each packet timed into the tick metrics
                      → RecvMessage(SockInfo)  src/Server/OnSever.cpp
                          → EnterCriticalSection(&cSerSection)
                          → rate-limit check (§9)
                          → decrypt if ENCODE_PACKET (§6)
                          → anti-replay check (§8)
                          → relay signature / ServerOnly refusal
                          → rsSanitizeClientPacket (below)
                          → switch(dwTransCode) — big opcode dispatch
                          → LeaveCriticalSection / goto quit
```

`lpsmSock->ExtData1` is cast to `rsPLAYINFO *` to look up per-player state
(`src/Server/OnSever.cpp`).

`rsSanitizeClientPacket` runs before the dispatch: it zeroes the receive buffer past the packet's size, so a
handler that reads its struct whole reads zero for the bytes a short packet did not send (never the previous
packet's), and ends the text fields handlers copy with `lstrcpy`: `szId`/`szName` of the account and character
commands (`ID_GETUSERINFO`, `INSRECORDDATA`, `DELRECORDDATA`, `ISRECORDDATA`, `CLAN_SERVICE`, `USER_ID`,
`GETRECORDDATA`, `CHECKIP`), the character names of the player reports (`PLAYERINFO`, `PLAYERINFO2`, `ADD_NPC`,
`DEL_NPC`) and `szMessage` of `ITEMDOC`, `OPEN_MYSHOP` and `REC_ADMIN_COMMAND`.

---

## 12. Critical Sections

| Section variable | Guards | Source |
|---|---|---|
| `cTransSection` | Thread-pool assignment queues and `TimeOut` flag modifications | `src/network/transport/smwsock.cpp` |
| `cSocketSection` | `smWSock[]` array access during connect/disconnect and `WaitReadMessage` checks | `src/network/transport/smwsock.cpp` |
| `cSendingSection` | a socket's send buffer and its queued packets (`Send`, `StartPendingSends`, `ClearPacketSendQue`) | `src/network/transport/smwsock.cpp` |
| `cSendingSection` | `smWINSOCK::Send()` when writing `smSendState.Buff` | `src/network/transport/smwsock.cpp` |
| `cSerSection` | Server-side `RecvMessage()` body | `src/Server/OnSever.cpp` |
| `cSection` | Client-side `rsTRANS_SERVER::RecvMessage()` and player list | `src/network/dispatch/netplay.cpp` |

---

## 13. NetType.h Feature Flags

Feature flags are in `src/app/config/NetType.h`; the XOR constant is selected
by `src/Language/language.h`, as indicated below:

| Flag | Status | Effect |
|---|---|---|
| `_NEW_ITEM_FORMCODE_` | **defined** | Enables new item authentication form-code |
| `_NEW_ITEM_FORMCODE2` | **defined** | Complex crypto item auth (CN/EN servers) |
| `_NEW_ITEM_FORMCODE3` | **defined** | Additional hybrid item auth (TH/JP) |
| `_WINMODE_DEBUG` | **defined** | Enables `_DEBUG_SOCKET`, extra logging |
| `_DEBUG_SOCKET` | **defined** (via `_WINMODE_DEBUG`) | Chat-buffer and log debug output in send/recv threads |
| `USE_NEW_SQLFUNCTIONS` | **defined** | Server uses new SQL function set |
| `USE_NEW_FEATURES` | **defined** | Enables miscellaneous new server features |
| `_PACKET_PASS_XOR` | **defined**, 0xED (`language.h`) | Static v1 chaining constant and initial v2 XOR byte; see §6.6 |
| `_SERVER_MODE_OLD` | **NOT defined** (commented out) | Old server mode |

---

## 14. Send Paths Summary

| Function | Encrypts? | Used for |
|---|---|---|
| `smWINSOCK::Send()` | No | Raw unencrypted send; server→client packets, simple C→S packets |
| `smWINSOCK::Send2()` | v2 for inputs below 8176 bytes; otherwise plain (see §6.1) | Standard encrypted client→server path; most game packets |
| `smWINSOCK::Send3()` | v1 for inputs below 8176 bytes; otherwise plain (see §6.1) | Legacy encrypted path |

A nonzero `ImpMode` requests queueing when the send state is busy. Queue insertion
can itself fail; invalid input and unavailable sockets are not made reliable by
this flag. The caller must inspect the returned result.

---

## 15. Decode Detection on Receive

Both client and server detect encrypted packets using the same high-16-bit mask check:

```c
// Client — src/network/dispatch/netplay.cpp
dwEncCode = (IPData[1] & 0xFFFF0000);
if ( dwEncCode == smTRANSCODE_ENCODE_PACKET || dwEncCode == smTRANSCODE_ENCODE_PACKET2 )
    // ENCODE_PACKET2 → return FALSE (reserved, unused); otherwise DecodePacket()

// Server — src/Server/OnSever.cpp
dwPacketCode = (IPData[1] & 0xFFFF0000);
if ( dwPacketCode == smTRANSCODE_ENCODE_PACKET )
    // DecodePacket()
```

`smTRANSCODE_ENCODE_PACKET2` is a reserved wrapper code the current client and server
do not use: the server never negotiates or decodes it, and the client drops it.

---

## 16. Reconnection

`smWINSOCK::ReconnectSock()` (`src/network/transport/smwsock.cpp`) closes and reopens the socket with the
stored `szIPAddr`/`dwPort`, then resets all counters (same as `ConnectSock`).  The socket's queued
packets are cleared via `ClearPacketSendQue(this)`.

---

## 17. Stale Thread Detection

`CheckLostTransThread()` (`src/network/transport/smwsock.cpp`) is called periodically to detect threads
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
bNear          = ciphertext[i] ^ bEncXor    // initially 0xED for English
```

## 19. Decoder boundary and interoperability requirements

The four encode/decode routines take pointers, not buffer spans. They do not
receive a separate allocation length and cannot establish that the claimed
packet length fits the caller's input or output allocation. A correct consumer
must establish the outer framing bound before decoding, require enough bytes
for the 12-byte envelope header, and require at least 16 bytes for an envelope
containing a complete eight-byte plaintext packet. Do not treat the outer
eight-byte minimum alone as sufficient for an encrypted message.

The routines restore the plaintext length and write decoded bytes before the
16-bit byte-sum comparison. On checksum failure the return value is zero, but
the destination has already been modified. The checksum is addition modulo
65536 over plaintext bytes 4 through `size - 1`; it is neither a keyed MAC
nor a collision-resistant digest. Success returns `sKey`, not the decoded
byte count. Callers use a zero return as failure. The seed fields are transmitted
in the envelope and the transformation is reversible; it does not provide
modern confidentiality or peer authentication.

For an independent parser or LLM-generated tool:

1. Keep TCP accumulation separate from logical packet decoding; never assume
   one `recv()` call equals one message.
2. Read the outer size and opcode as four-byte little-endian values, independent
   of the host pointer size; retain incomplete headers between reads.
3. Validate both outer and decoded lengths, then validate the opcode-specific
   payload before casting/accessing fields. A frame within 8192 bytes can still
   contain invalid nested counts or truncated structures.
4. Apply the exact byte arithmetic in §6: unsigned 32-bit key wrapping,
   unsigned 16-bit checksum wrapping, and low-byte XOR operands.
5. Match the peer's chaining XOR and envelope marker selection. A v1 marker
   does not uniquely identify which sending wrapper was used, because v2
   also ORs the v1 marker into its key.
6. Treat replay-window rejection, decoder failure, queue rejection, socket
   closure, and handler-level rejection as different outcomes. None is an
   application-level delivery acknowledgement.

For example, an eight-byte plaintext message produces a sixteen-byte envelope:
the original four-byte size is replaced by a twelve-byte envelope prefix, and
the four opcode bytes become ciphertext at offsets 12 through 15. A 24-byte
plaintext message produces 32 bytes on the wire. Neither transformation adds
a terminator or aligns the packet to a pointer-sized boundary.
