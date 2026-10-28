# Packets: World State & Movement

**Scope:** Continuous in-world synchronisation — player/NPC state broadcast, position
reporting, player-spawn/despawn, area transitions, and keepalive heartbeats.

**Cross-links:**
- `docs/networking/protocol-packets.md` — opcode master table (do not duplicate)
- `docs/networking/client-netplay.md` — `RecvMessage` dispatch overview
- `docs/networking/server-architecture.md` — socket model, threading
- `docs/gameplay/movement-and-collision.md` — fixed-point coordinate system

---

## Table of Contents

1. [Fixed-Point Coordinate System](#1-fixed-point-coordinate-system)
2. [Socket Identities](#2-socket-identities)
3. [Server-Authoritative Model](#3-server-authoritative-model)
4. [Opcode Quick Reference](#4-opcode-quick-reference)
5. [smTRANSCODE_TRANSPLAYDATA (0x48470013)](#5-smtranscode_transplaydata-0x48470013)
6. [smTRANSCODE_PLAYDATAGROUP (0x48470014)](#6-smtranscode_playdatagroup-0x48470014)
7. [smTRANSCODE_PLAYDATA1 (0x48470010)](#7-smtranscode_playdata1-0x48470010)
8. [smTRANSCODE_PLAYDATA2 / PLAYDATA3 (0x48470011/12)](#8-smtranscode_playdata2--playdata3-0x4847001112)
9. [smTRANSCODE_POSITION (0x48471002)](#9-smtranscode_position-0x48471002)
10. [smTRANSCODE_PLAYERINFO (0x48470020)](#10-smtranscode_playerinfo-0x48470020)
11. [smTRANSCODE_PLAYERINFO_Q (0x4847004C)](#11-smtranscode_playerinfo_q-0x4847004c)
12. [smTRANSCODE_WARPFIELD (0x48470040)](#12-smtranscode_warpfield-0x48470040)
13. [smTRANSCODE_PLAYLIST / CONTINUEDATA / IPLIST](#13-smtranscode_playlist--continuedata--iplist)
14. [smTRANSCODE_ADD_STARTPOSI / DEL_STARTPOSI (0x48470060/61)](#14-smtranscode_add_startposi--del_startposi-0x4847006061)
15. [smTRANSCODE_ADD_NPC / DEL_NPC (0x48470070/71)](#15-smtranscode_add_npc--del_npc-0x4847007071)
16. [smTRANSCODE_OPENMONSTER (0x48470039)](#16-smtranscode_openmonster-0x48470039)
17. [Heartbeat / Keepalive Packets](#17-heartbeat--keepalive-packets)
18. [Packet Encryption Layer](#18-packet-encryption-layer)
19. [Timing and Send Intervals](#19-timing-and-send-intervals)
20. [Anti-Cheat Validation in Movement Packets](#20-anti-cheat-validation-in-movement-packets)
21. [Sequencing Diagram](#21-sequencing-diagram)

---

## 1. Fixed-Point Coordinate System

All world positions are stored as 32-bit integers in a fixed-point format.

| Symbol | Value | Meaning |
|--------|-------|---------|
| `FLOATNS` | `8` | Right-shift amount to obtain world units | `smType.h` (removed; now `src/core/GameUnits.h`) |
| `fONE` | `256` | One world unit in fixed-point | `smType.h` (removed; now `src/core/GameUnits.h`) |
| `SizeMAPCELL` | `64` | One map cell = 64 world units | `smType.h` (removed; now `src/core/GameUnits.h`) |

So a raw coordinate value of `X` means `X / 256` world units; the minimum resolution is `1/256` of a world unit.  To convert a map-cell position `cx` to a raw coordinate: `cx * 64 * 256 = cx << (6+8) = cx << 14`.

Angles are stored as integers in `ANGCLIP = ANGLE_MASK` units (look-up table `GetSin[]`/`GetCos[]` indexed by `Angle.y & ANGCLIP`).

---

## 2. Socket Identities

The client maintains up to four simultaneous TCP connections to game-server processes.  Each is identified by a pointer variable in `netplay.cpp`:

| Variable | Purpose | Notes |
|----------|---------|-------|
| `smWsockServer` | Primary game server | always present; `POSITION` keepalive sent here |
| `smWsockDataServer` | Data server (character persistence) | may equal `smWsockServer` |
| `smWsockUserServer` | User server (player-to-player relay) | `smTRANS_PLAYDATA` stream sent here |
| `smWsockExtendServer` | Extend / secondary game server | another relay for wider-area coverage |
| `lpWSockServer_DispArea[0/1]` | Area server(s) | used when `AreaServerMode` is true |

On the server side, `OnSever.cpp` receives all packets on the main game-server listen socket (`smWSock[]` array, `CONNECTMAX` entries); each connected client is tracked by `rsPLAYINFO rsPlayInfo[CONNECTMAX]`.  `CONNECTMAX` is 1024 for the normal game server and 4096 for the data server (`#ifdef _W_DATA_SERVER`); client-side `CONNECTMAX = 64`.  Source: `src/network/transport/smwsock.h:68–92`.

---

## 3. Server-Authoritative Model

**Client predicts, server corrects.**

1. Every `PLAYSERVER_SENDCOUNTER` frames (~1 second / 70 game frames at 70 Hz,
   `src/game/actors/character.h:39`) the client calls `SendPlayDataToServer()` which forwards
   `rsTRANS_SERVER::SendPlayData()` → sends `TRANS_PLAYPOS` on `smWsockServer`.

2. Every 64 game frames **and** at least 400 ms apart
   (`NET_SENDING_WAIT_TIME = 400`, `src/network/dispatch/netplay.cpp:6117`), the client calls
   `smCHAR::MakeTransPlayData( srTransBuff, 0x40 )` and sends the resulting
   `smTRANS_PLAYDATA` packet on `smWsockUserServer`.

3. The server stores the received state in `rsPLAYINFO::Position` and
   `srPlayBuff[]`.  On the next iteration of `srTransPlayUserData()` or
   `srTransPlayData()` the server fans the state out to all nearby players inside
   a `smPLAYDATA_GROUP` wrapper.

4. The server **never sends corrections** for ordinary movement (no explicit
   correction packet exists for movement).  The closest thing to server-authoritative
   correction is `smTRANSCODE_WARPFIELD` (section 12), which teleports the client to
   a new position, and the disconnect triggered if `Hp[0]` is out of range on
   `smTRANSCODE_POSITION` receipt.

5. Monsters run entirely on the server.  `smCHAR::MakeTransPlayData()` is called
   every 64 server frames (period `(srAutoPlayCount & 0x3F)==0`,
   `src/server/OnSever.cpp:9449–9450`) and the result stored in
   `smCHAR::srTransBuff`.  `srTransPlayData()` reads those buffers and relays them
   to each nearby player.

---

## 4. Opcode Quick Reference

| Opcode Constant | Hex Value | Direction | Purpose |
|-----------------|-----------|-----------|---------|
| `smTRANSCODE_PLAYDATA1` | `0x48470010` | S→C | 1-frame position/action snapshot |
| `smTRANSCODE_PLAYDATA2` | `0x48470011` | S→C | 2-frame motion (legacy, rarely emitted) |
| `smTRANSCODE_PLAYDATA3` | `0x48470012` | S→C | 3-frame motion (legacy, rarely emitted) |
| `smTRANSCODE_TRANSPLAYDATA` | `0x48470013` | C→S, S→C | Full motion-state with effects |
| `smTRANSCODE_PLAYDATAGROUP` | `0x48470014` | S→C | Batch group wrapper |
| `smTRANSCODE_POSITION` | `0x48471002` | C→S | Client position keepalive (~1 Hz) |
| `smTRANSCODE_PLAYLIST` | `0x48471003` | S→C | Player list (dead code, no-op) |
| `smTRANSCODE_CONTINUEDATA` | `0x48471004` | C→S | Request area continuation data |
| `smTRANSCODE_IPLIST` | `0x48471000` | S→C | IP list for P2P (dead code, no-op) |
| `smTRANSCODE_PLAYERINFO` | `0x48470020` | C→S, S→C | Full character info on spawn |
| `smTRANSCODE_PLAYERINFO_Q` | `0x4847004C` | S→C | Quick character info (smaller) |
| `smTRANSCODE_WARPFIELD` | `0x48470040` | S→C | Server-forced teleport |
| `smTRANSCODE_ADD_STARTPOSI` | `0x48470060` | C→S (admin) | Add NPC/monster spawn point |
| `smTRANSCODE_DEL_STARTPOSI` | `0x48470061` | C→S (admin) | Delete spawn point |
| `smTRANSCODE_ADD_NPC` | `0x48470070` | C→S (admin) | Place NPC character |
| `smTRANSCODE_DEL_NPC` | `0x48470071` | C→S (admin) | Remove NPC character |
| `smTRANSCODE_OPENMONSTER` | `0x48470039` | C→S (admin) | Spawn event monster |
| `smTRANSCODE_CHECK_NETSTATE` | `0x4847008B` | C→S | Keepalive to game server |
| `smTRANSCODE_CHECK_NETSTATE2` | `0x4847008E` | C→S | Keepalive to data server |
| `smTRANSCODE_CHECK_NETSTATE20` | `0x5047008E` | S→C | Data server echo |
| `smTRANSCODE_CHECK_NETSTATE3` | `0x4847008F` | C→S | Keepalive to user server |
| `smTRANSCODE_CHECK_NETSTATE4` | `0x48470090` | C→S | Keepalive to extend server |
| `smTRANSCODE_CHECK_NETSTATE5` | `0x48470091` | C→S | Keepalive to area server |

---

## 5. smTRANSCODE_TRANSPLAYDATA (0x48470013)

### Overview

The primary per-character motion update.  Used in **both** directions:
- **C→S**: client sends its own motion state to the user server (~1.1 Hz).
- **S→C**: server echoes other players' motion state inside a `PLAYDATAGROUP`.
  Monsters/NPCs also use this opcode.

### Payload Structure

#### Fixed Header — `smTRANS_PLAYDATA` (`src/network/protocol/smPacket.h:1803–1819`)

| Byte offset | Type | Field | Meaning |
|-------------|------|-------|---------|
| 0 | `int` | `size` | Total byte count of this entire packet (header + all `smTRANS_PLAYBUFF` entries + appended effect sub-packets) |
| 4 | `int` | `code` | `smTRANSCODE_TRANSPLAYDATA` = `0x48470013` |
| 8 | `DWORD` | `dwObjectSerial` | Object serial of the character this data describes |
| 12 | `DWORD` | `dwTarget` | Object serial of the character being targeted (`0` = none) |
| 16 | `int` | `PlayBuffCnt` | Number of `smTRANS_PLAYBUFF` entries that follow immediately after this struct |
| 20 | `int` | `StartPosi` | First play-buffer ring index (scaled, for interpolation) |
| 24 | `short[2]` | `Hp[2]` | `[0]` current HP, `[1]` maximum HP |
| 28 | `DWORD` | `dwAutoCharCode` | Monster type code (`smCharInfo.dwAutoCharCode`); `0` for player characters |
| 32 | `short[2]` | `wArea[2]` | `[0]` primary field code, `[1]` secondary field code |
| 36 | `BYTE[4]` | `bUpdateInfo[4]` | Update counter: `[0]` triggers a `GETPLAYERINFO` request if it changes, `[1]` skill point counter, `[2]`/`[3]` unused (set 0) |
| 40 | `BYTE[4]` | `bEventInfo[4]` | Packed events: `[0]` = character level (`TRANS_PLAYDATA_EVENT_LEVEL`), `[1]` = potion-use log (low 4 bits) and critical-hit flag (high 4 bits) (`TRANS_PLAYDATA_EVENT_POTION`), `[2]` = skill visual mask `dwDispAppSkill` (`TRANS_PLAYDATA_EVENT_SKIL`), `[3]` = count of appended effect sub-packets (`TRANS_PLAYDATA_EVENT_EXT`) |

Total fixed header size: **44 bytes**.

#### Variable Part — `smTRANS_PLAYBUFF` array (`src/network/protocol/smPacket.h:1792–1795`)

`PlayBuffCnt` entries follow directly after the fixed header:

| Byte offset (within entry) | Type | Field | Meaning |
|----------------------------|------|-------|---------|
| 0 | `int` | `BuffCount` | Normalized time index for interpolation (frames × pBuffStep) |
| 4 | `smPLAYBUFF` | `PlayBuff` | Snapshot (see below) |

Each `smPLAYBUFF` (`src/network/protocol/smPacket.h:1741–1748`):

| Byte offset | Type | Field | Meaning |
|-------------|------|-------|---------|
| 0 | `int` | `x` | X coordinate (fixed-point, `fONE = 256`) |
| 4 | `int` | `y` | Y coordinate |
| 8 | `int` | `z` | Z coordinate |
| 12 | `DWORD` | `frame` | Animation frame counter; upper bits `[31:24]` are `frame >> CHAR_FRAME_SELSHIFT(24)` used for animation track selection |
| 16 | `short[4]` | `angle[4]` | `[0]`=X angle, `[1]`=Y (yaw), `[2]`=Z angle, `[3]`=action/motion state code |
| 24 | `short[4]` | `wStickItems[4]` | Inventory slot indices for equipped items: `[0]`=body, `[1]`=left-hand, `[2]`=right-hand, `[3]`=skill item |
| 32 | `DWORD` | `dwTargetSerial` | Object serial of currently targeted entity |

`sizeof(smPLAYBUFF) = 36 bytes`.  `sizeof(smTRANS_PLAYBUFF) = 40 bytes`.

#### Appended Effect Sub-packets

When `bEventInfo[TRANS_PLAYDATA_EVENT_EXT]` is non-zero, that many `smEFFECT_ITEM`
structures follow the last `smTRANS_PLAYBUFF` entry.  Each starts with `int size, int code`.
Known codes: `smTRANSCODE_EFFECT_ITEM` (0x48478000), `smTRANSCODE_EFFECT_WEAPON`
(0x48478002), `smTRANSCODE_EFFECT_STUN` (0x48478004), `smTRANSCODE_EFFECT_CURSE`
(0x48478006), `smTRANSCODE_EFFECT_ICE` (0x48478008),
`smTRANSCODE_EFFECT_POISION` (0x4847800A), `smTRANSCODE_EFFECT_VANISH`
(0x4847800C), `smTRANSCODE_EFFECT_KEEPSKILL` (0x48479020).

All hex values verified in `src/network/protocol/smPacket.h:159–172`.

### Client-Side Sender

`smCHAR::MakeTransPlayData( char *lpTargetBuff, int SendTime, int pBuffStep )`
`src/game/actors/character.cpp:10592`

Called from `src/network/dispatch/netplay.cpp:6291`:
```
lpCurPlayer->MakeTransPlayData( lpCurPlayer->srTransBuff, 0x40 );
lpsmSock->Send( lpCurPlayer->srTransBuff, ((smTRANS_PLAYDATA*)lpCurPlayer->srTransBuff)->size, TRUE );
```

`SendTime = 0x40` (64 frames).  The function samples `PlayBuff[]` (circular ring of 256
`smPLAYBUFF` snapshots, `PLAYBUFF_SIZE = 256`, `src/game/actors/character.h:8`) over the last 64
frames, emitting a keyframe whenever the action code or animation track changes.  If the
player is standing still, `PlayBuffCnt` is reduced to 1 (single keyframe).

The built packet is stored in `smCHAR::srTransBuff[TRANS_BUFF_SIZE]` (`src/game/actors/character.h:511`)
and its size in `smCHAR::srTransBuffSize` (`src/game/actors/character.h:512`).

Sending condition (all must be true, `src/network/dispatch/netplay.cpp:6271–6294`):
- `(lpCurPlayer->PlayBuffCnt & 0x3F) == 0` — every 64 ticks
- `dwTime > NET_SENDING_WAIT_TIME` (400 ms since last send)
- `lpCurPlayer->dwObjectSerial != 0` — character is fully initialised

Socket: `smWsockUserServer` (or `lpWSockServer_DispArea[OnStageField]` if `AreaServerMode`).

### Server-Side Receiver

`case smTRANSCODE_TRANSPLAYDATA:` at `src/server/OnSever.cpp:21574`

1. Sanity-check: `lpTransPlayData->PlayBuffCnt >= 32` → drop and `break`.
2. If `PlayBuffCnt <= 1`: set `PlayBuffSleep = 1` (standing/idle flag); store in
   `srPlayBuff[srPLAYBUFF_MAX]` (index 4).  Otherwise: store in
   `srPlayBuff[srRecvPlayBuffCnt & srPLAYBUFF_MASK]` and increment `srRecvPlayBuffCnt`.
   (`srPLAYBUFF_MAX = 4`, `srPLAYBUFF_MASK = 3`, `src/network/protocol/smPacket.h:938–939`).
3. Update HP: `lpPlayInfo->smCharInfo.Life[0/1] = lpTransPlayData->Hp[0/1]`.
4. Update level: `lpPlayInfo->smCharInfo.Level = bEventInfo[TRANS_PLAYDATA_EVENT_LEVEL]`.
5. Extract last `smTRANS_PLAYBUFF` entry and copy its `x/y/z` into
   `lpPlayInfo->Position.x/y/z`; set `lpPlayInfo->Position.Area = wArea[0]`.
6. Run `rsCheckPlayField(lpPlayInfo)` — validates that the character is inside a legal
   field boundary.
7. Macro detection: if position changes < 80 world units or angle unchanged for too long,
   server flags suspicious behaviour.
8. If `bUpdateInfo[0]` differs from server's `smCharInfo.bUpdateInfo[0]` and the counter
   has reached a threshold, the server sends a `GETPLAYERINFO` request back to the client.
9. HP validity check: `Hp[0] < 0` or `Hp[0] > (Hp[1] << 1)` → `DisconnectUser()`.
10. Deadlock timer reset: `dwRecvTimePlayBuff = dwTime`.  If 4 minutes elapse without a
    packet, the server disconnects the client.

### Client-Side Receiver (from server)

`smCHAR::RecvPlayData2( char *lpData )` at `src/game/actors/character.cpp:9796`

Called from `rsTRANS_SERVER::RecvMessage` for `case smTRANSCODE_TRANSPLAYDATA:` at
`src/game/actors/character.cpp:9850`.

Key actions:
- Copy HP into `smCharInfo.Life[0/1]`.
- If `PlayBuffCnt > 1`: for each consecutive pair of `smTRANS_PLAYBUFF` entries call
  `MakePlayBuffFromRecvData()` to interpolate intermediate frames into the local
  `PlayBuff[]` ring.
- If `PlayBuffCnt == 1`: snap position directly; update equipped-item visuals
  (`wStickItems`).
- Process appended effect sub-packets (ice/poison/stun/vanish etc.).

### State Mutated

Server: `rsPLAYINFO::Position`, `smCharInfo.Life[]`, `smCharInfo.Level`,
`srPlayBuff[]`, `srRecvPlayBuffCnt`, `PlayBuffSleep`.

Client: `smCHAR::PlayBuff[]`, `smCharInfo.Life[]`, `LevelLog`, `PotionLog`,
`CriticalLog`, `dwDispAppSkill`, `wStickItems[]`, various effect state variables.

---

## 6. smTRANSCODE_PLAYDATAGROUP (0x48470014)

### Overview

The group wrapper that carries all world-state data to a client each tick.  The server
packs multiple motion blobs (from nearby players and monsters) into a single UDP-sized
TCP send to avoid per-entity overhead.

### Direction and Socket

**S→C**, sent on each client's individual `lpsmSock` (the accepted TCP connection on the
game-server listen socket).

### Payload Structure

#### Header — `smPLAYDATA_GROUP` (`src/network/protocol/smPacket.h:1727–1731`)

| Offset | Type | Field | Meaning |
|--------|------|-------|---------|
| 0 | `int` | `size` | Total byte count of this group packet |
| 4 | `int` | `code` | `smTRANSCODE_PLAYDATAGROUP` = `0x48470014` |
| 8 | `int` | `PlayDataCnt` | Number of individual motion blobs that follow |
| 12 | `DWORD` | `dwSendCode` | `0x80000000 | (SendPlayGroupCount & 0x00FFFFFF)` for monster packets; `SendPlayGroupCount & 0x00FFFFFF` for player packets |

Size: `sizeof(smPLAYDATA_GROUP) = 16 bytes`.

#### Body — variable array of motion blobs

Each blob starts with `int size, int code` at its first two `int` fields, so the client
advances by `((smPLAYDATA*)ptr)->size` to find the next blob.

Blob opcodes and types:
- `smTRANSCODE_TRANSPLAYDATA` (0x48470013) → `smTRANS_PLAYDATA` + variable suffixes
- `smTRANSCODE_PLAYDATA1` (0x48470010) → `smPLAYDATA` (compact, far-distance fallback)

#### Optional Trailing Commands

After the last blob, there may be an `smTRANS_COMMAND` or `smTRANS_COMMAND_EX`
with code `smTRANSCODE_PLAY_COMMAND` (0x48470018).  The client checks
`lpTransCommand->WParam == lpCurPlayer->dwObjectSerial` before accepting.
If accepted, `LParam` selects the event:
- `smCOMMAND_PLAY_BABEL` (0x200) — Babel Tower access granted
- `smCOMMAND_PLAY_BELSS_CASTLE` (0x210) — Bless Castle state update
- `smCOMMAND_PLAY_PK_FIELD` (0x220) — PK field activation

`src/network/dispatch/netplay.cpp:1811–1886`.

### Server-Side Sender — Monsters/NPCs

`srTransPlayData( rsPLAYINFO *lpPlayInfo )` at `src/server/OnSever.cpp:9780`

- Iterates `chrAutoPlayer[]` ring (up to `AUTOPLAYER_MAX = 2048` entries,
  `src/server/OnSever.cpp:685`).
- Distance threshold: `dist < DIST_TRANSLEVEL_CONNECT` for inclusion.
  - `dist < DIST_TRANSLEVEL_HIGH`: full `smTRANS_PLAYDATA` blob from `srTransBuff`.
  - Otherwise (far): compact `smPLAYDATA` blob with `PLAYDATA1` code, no effect data.
- Buffer overflow guard: if accumulated size approaches `TRANS_BUFF_SIZE` (4096 bytes,
  `src/network/protocol/smPacket.h:498`), the current partial group is flushed immediately and a new group
  started.
- Priority: `lpPlayInfo->lpChrTarget` (player's current attack target) is always sent
  first, regardless of iteration order.
- Maximum entities per group: `TRANS_MAX_CHAR_LIMIT` = 24–28 (build-dependent,
  `src/server/OnSever.cpp:695–699`).

### Server-Side Sender — Other Players

`srTransPlayUserData( rsPLAYINFO *lpPlayInfo )` at `src/server/OnSever.cpp:10054`

- Iterates `rsPlayInfo[]` (connected players), up to `CONNECTMAX` = 1024 (game server) /
  4096 (data server) per tick.
- View distance: `rsConnectViewDist` (defaults to `DIST_TRANSLEVEL_CONNECT`,
  `src/server/OnSever.cpp:10051`).
- Per-target frame pointer: `lpPlayInfo->dwSendFrames[ClipCnt]` tracks the last
  `srRecvPlayBuffCnt` value sent to this client for each other player, enabling
  differential relay (no duplicate frames).
- Maximum entities: `TRANS_MAX_USER_LIMIT` = 16–18 (build-dependent).
- Chat messages piggybacked via `smTRANSCODE_WHISPERMESSAGE` inside the same loop.

### Client-Side Receiver

`case smTRANSCODE_PLAYDATAGROUP:` at `src/network/dispatch/netplay.cpp:1716`

1. Cast to `smPLAYDATA_GROUP *`.
2. If `!(dwSendCode & 0x80000000)` → `rsRecvUserServer = TRUE` (marks user-server alive).
3. Determine `ServerCode` based on which socket delivered the packet.
4. Iterate `PlayDataCnt` blobs:
   - Find `lpChar` via `FindAutoPlayer( lpPlayData1->dwObjectSerial )`.
   - If found: `lpChar->RecvPlayData2( lpTransBuff )`.
   - If not found and `RcvCnt < 8` (or `< 16` for `TRANSPLAYDATA`): allocate new
     `smCHAR`, request full info via `smTRANSCODE_GETPLAYERINFO`.
   - Advance `lpTransBuff += lpPlayData1->size`.

### State Mutated

Server: sends data, no server state mutated.  Client: `smCHAR::PlayBuff[]` of all
visible characters, `rsRecvUserServer` flag.

---

## 7. smTRANSCODE_PLAYDATA1 (0x48470010)

### Overview

Compact single-frame snapshot for **far-distance** or **dead** characters, used as a
lightweight fallback inside `smPLAYDATA_GROUP` when the full `smTRANS_PLAYDATA` is too
expensive.

### Payload — `smPLAYDATA` (`src/network/protocol/smPacket.h:1753–1765`)

| Offset | Type | Field | Meaning |
|--------|------|-------|---------|
| 0 | `int` | `size` | `sizeof(smPLAYDATA)` |
| 4 | `int` | `code` | `smTRANSCODE_PLAYDATA1` = `0x48470010` |
| 8 | `DWORD` | `dwObjectSerial` | Character object serial |
| 12 | `int` | `x` | X position (fixed-point) |
| 16 | `int` | `y` | Y position |
| 20 | `int` | `z` | Z position |
| 24 | `short[4]` | `angle[4]` | `[0–2]` = XYZ angles, `[3]` = motion-state code |
| 32 | `DWORD` | `frame` | Animation frame |
| 36 | `DWORD` | `dwAutoCharCode` | Monster auto-char code |

`sizeof(smPLAYDATA) = 40 bytes`.

### Sender

Server: inside `srTransPlayData()` at `src/server/OnSever.cpp:9896–9916` (monsters) and
`srTransPlayUserData()` at `src/server/OnSever.cpp:10224–10240` (players).  Emitted
when `dist >= DIST_TRANSLEVEL_HIGH` and the character is not dead.

For far players (distance ≥ `DIST_TRANSLEVEL_HIGH`) all angle fields and `frame` are set
to zero by `srTransPlayUserData()`.

### Receiver

`smCHAR::RecvPlayData2()` case `smTRANSCODE_PLAYDATA1` at `src/game/actors/character.cpp:9811–9848`:
calls `MakePlayBuffFromPosi()` to synthesise a path to the given position.

---

## 8. smTRANSCODE_PLAYDATA2 / PLAYDATA3 (0x48470011/12)

### Overview

Two- and three-frame motion snapshots defined in `src/network/protocol/smPacket.h:1767–1788`.

`smPLAYDATA2` contains `BuffCount[2]` and `PlayBuff[2]` (begin + end).
`smPLAYDATA3` contains `BuffCount[3]` and `PlayBuff[3]` (begin + last + change).

Both also carry `dwTarget` (target serial).

**These opcodes are present in the client's loading-phase exclusion list
(`src/network/dispatch/netplay.cpp:1433–1438`) but no server code currently emits them.**  They appear to
be superseded by `smTRANS_PLAYDATA`+`PLAYDATAGROUP` and are documented here for
completeness only.

---

## 9. smTRANSCODE_POSITION (0x48471002)

### Overview

Client-to-server position keepalive / heartbeat.  Sent approximately once per second
(every `PLAYSERVER_SENDCOUNTER = 70` game frames at ~70 Hz, `src/game/actors/character.h:39`).

### Payload — `TRANS_PLAYPOS` (`src/network/protocol/smPacket.h:778–783`)

| Offset | Type | Field | Meaning |
|--------|------|-------|---------|
| 0 | `int` | `size` | `sizeof(TRANS_PLAYPOS)` |
| 4 | `int` | `code` | `smTRANSCODE_POSITION` = `0x48471002` |
| 8 | `DWORD` | `rsPlayPos.Area` | Field code: `LOW WORD` = world, `HIGH WORD` = area (from `StageField[OnStageField]->FieldCode`, or `-1` if not on any stage) |
| 12 | `int` | `rsPlayPos.x` | X coordinate (fixed-point) |
| 16 | `int` | `rsPlayPos.y` | Y coordinate |
| 20 | `int` | `rsPlayPos.z` | Z coordinate |
| 24 | `short` | `Hp[0]` | Current HP (`sinGetLife()`, or 0 if character is dead) |
| 26 | `short` | `Hp[1]` | Maximum HP (`smCharInfo.Life[1]`) |

`sizeof(TRANS_PLAYPOS) = 28 bytes`.

### Client Sender

`rsTRANS_SERVER::SendPlayData( smCHAR *lpChar )` at `src/network/dispatch/netplay.cpp:4442`.

Called from `SendPlayDataToServer()` at `src/network/dispatch/netplay.cpp:5892–5924`.

Distance optimisation: every other call (`TransPlayPosCount & 1 == 0`), if the position
has moved less than 16 world units from `TransPlayPosLast` and HP is positive, the send
is skipped.

Sent to: `smWsockServer` and `smWsockExtendServer` (if different).  In `AreaServerMode`
also to `lpWSockServer_DispArea[SubArea]` if the sub-area socket differs from the main.

### Server Receiver

`case smTRANSCODE_POSITION:` at `src/server/OnSever.cpp:21171`

1. `memcpy( &lpPlayInfo->Position, &lpTransPlayPos->rsPlayPos, sizeof(rsPLAYPOS) )`.
2. Update `smCharInfo.Life[0/1]` from `Hp[0/1]`.
3. Deadlock timer: if `dwRecvTimePlayBuff` is set and more than 4 minutes have elapsed
   since last receipt → `DisconnectUser()`.
4. Reset `dwRecvTimePlayBuff = dwTime`.
5. HP sanity: `Hp[0] < 0` or `Hp[0] > (Hp[1] << 1)` → `DisconnectUser()`.
6. Party update: if player is a party master and `AreaServer.IP_Count > 0`, increments
   `PartyUpdateFlag` and calls `UpdatePartyPlayInfo()`.

### State Mutated

Server: `rsPLAYINFO::Position`, `smCharInfo.Life[]`, `dwRecvTimePlayBuff`.

### Anti-Cheat Notes

The HP check at step 5 provides minimal anti-cheat protection.  Fake HP values (negative
or greater than twice the maximum) cause immediate disconnection.

---

## 10. smTRANSCODE_PLAYERINFO (0x48470020)

### Overview

Full character info packet used when a character first becomes visible to another client.
Sent by the **client** after connecting (includes the player's own `smCHAR_INFO`) and
also used by the server to relay another player's info on request.

### Payload — `smTRNAS_PLAYERINFO` (`src/network/protocol/smPacket.h:1863–1875`)

| Offset | Type | Field | Meaning |
|--------|------|-------|---------|
| 0 | `int` | `size` | Total size |
| 4 | `int` | `code` | `smTRANSCODE_PLAYERINFO` = `0x48470020` |
| 8 | `smCHAR_INFO` | `smCharInfo` | Full character stats/appearance struct (see `src/network/protocol/smPacket.h:644–749`) |
| 8+sizeof(smCHAR_INFO) | `DWORD` | `dwObjectSerial` | Character's unique object serial |
| ... | `int` | `x,y,z` | Current world position (fixed-point) |
| ... | `int` | `ax,ay,az` | Current angles |
| ... | `int` | `state` | Additional state flags |

`smCHAR_INFO` is approximately 800+ bytes (contains all stat fields, model names, clan
info etc.).  `smCHAR_INFO_QUICK_SIZE = 192`, `smCHAR_INFO_QUICK_SIZE2 = 352` are
abbreviated sizes used by the quick variant (`src/network/protocol/smPacket.h:752–753`).

### Client Sender

When the client first connects to the game server, it sends `smTRANSCODE_PLAYERINFO`
with its full `smCHAR_INFO`.  Socket: `smWsockServer`.

### Server Receiver

`case smTRANSCODE_PLAYERINFO:` at `src/server/OnSever.cpp:21410`

Key actions:
1. `memcpy( &lpPlayInfo->smCharInfo, &lpTransPlayerInfo->smCharInfo, sizeof(smCHAR_INFO) )`.
2. Compute `dwCode_Name = GetSpeedSum( szName )` for tamper detection.
3. (If `_SECURITY_UPDATE`) validate `dwLoginServerSafeKey`.
4. Set `lpPlayInfo->dwObjectSerial` from `smCharInfo.dwObjectSerial`.
5. Compute `sLimitDamage` bounds.
6. Reply with `smTRANSCODE_CONNECTED` carrying `dwObjectSerial` and connect time.
7. Check for duplicate-login (same name already on another socket) and disconnect the
   old session.
8. Check model file names via `rsCheckActiveFile()` if `CheckModelFile` is set.
9. Send `rsServerConfig.AreaServer` data if area-server IPs are configured.
10. Set `TransInfoFlag = TRUE` (marks player as active).

### Client Receiver

`case smTRANSCODE_PLAYERINFO:` at `src/network/dispatch/netplay.cpp:1687`

Calls `lpChar->RecvPlayData( pData )` then `RequestPartyPlayers( lpChar )`.
Caches info in `SaveCharInfoCache()` for monsters/enemies. The cache holds
`CHARINFO_CACHE_MAX` (200) entries keyed by the name hash; once full, each new
name replaces the oldest entry (ring order), so lookups by `GetCharInfoCache()`
see the 200 most recently cached names.

---

## 11. smTRANSCODE_PLAYERINFO_Q (0x4847004C)

### Overview

Quick (smaller) variant of player info, defined as `smTRNAS_PLAYERINFO_QUICK`
(`src/network/protocol/smPacket.h:1877–1889`).  Contains the same fields as `smTRNAS_PLAYERINFO` but
`smCHAR_INFO` follows the position/state fields instead of leading them.

### Sender

`rsSendPlayerInfoQuick()` called from `case smTRANSCODE_GETPLAYERINFO:` on the server
(`src/server/OnSever.cpp:21237`).  Used for non-admin players to reduce bandwidth.

### Receiver

`case smTRANSCODE_PLAYERINFO_Q:` at `src/network/dispatch/netplay.cpp:1705`; same dispatch as
`PLAYERINFO`.

---

## 12. smTRANSCODE_WARPFIELD (0x48470040)

### Overview

Server-authoritative teleport.  The server sends this to force the client to change map
areas or to enforce event-zone transitions (SoD rounds, Bless Castle, PK fields).

### Payload — `smTRANS_COMMAND` (`src/network/protocol/smPacket.h:983–992`)

| Offset | Type | Field | Meaning |
|--------|------|-------|---------|
| 0 | `int` | `size` | `sizeof(smTRANS_COMMAND) = 24` |
| 4 | `int` | `code` | `smTRANSCODE_WARPFIELD` = `0x48470040` |
| 8 | `int` | `LParam` | Destination Z coordinate (fixed-point) |
| 12 | `int` | `WParam` | Destination field code |
| 16 | `int` | `SParam` | Destination X coordinate (fixed-point) |
| 20 | `int` | `EParam` | (unused / zero in most warps) |

### Server Senders

Multiple sites in `src/server/OnSever.cpp`:
- SoD round transition: `src/server/OnSever.cpp:4914–4944`
- SoD time-out: `src/server/OnSever.cpp:5048–5052`
- Various event warps: `src/server/OnSever.cpp:18759`, `19870`, `19898`
- Bless Castle end: inside `PLAYDATAGROUP` trailing command `smCOMMAND_PLAY_BELSS_CASTLE`,
  `src/network/dispatch/netplay.cpp:1864–1868`

Example construction (SoD village warp):
```cpp
smTransCommand.code  = smTRANSCODE_WARPFIELD;
smTransCommand.size  = sizeof( smTRANS_COMMAND );
smTransCommand.WParam = rsSOD_VILLAGE;          // field code
smTransCommand.SParam = StageArea[rsSOD_VILLAGE].lpField->cX * fONE;  // X
smTransCommand.LParam = StageArea[rsSOD_VILLAGE].lpField->cZ * fONE;  // Z
rsPlayInfo[cnt].lpsmSock->Send2( &smTransCommand, smTransCommand.size, TRUE );
```

### Client Receiver

`case smTRANSCODE_WARPFIELD:` at `src/network/dispatch/netplay.cpp:2806`

1. Close all nearby characters: `CloseEachPlayer()`.
2. Call `WarpFieldNearPos( WParam, SParam, LParam, &x, &z )` to find the nearest valid
   spawn point inside the destination field.
3. `lpCurPlayer->SetPosi( SParam, 0, LParam, 0, 0, 0 )` — teleport character.
4. Snap camera to new position.
5. Re-evaluate `OnStageField` by calling `GetFloorHeight` on `smGameStage[0]` and
   `smGameStage[1]`.

Special case: if warping to `rsSOD_FIELD` while in `rsSOD_VILLAGE`, trigger the Bellatra
loading effect before the warp.

### State Mutated

Client: `lpCurPlayer->pX/pY/pZ`, `OnStageField`, `TraceCameraPosi`, `TraceTargetPosi`.
All nearby `smCHAR` objects closed.

---

## 13. smTRANSCODE_PLAYLIST / CONTINUEDATA / IPLIST

### smTRANSCODE_PLAYLIST (0x48471003)

`case smTRANSCODE_PLAYLIST:` at `src/network/dispatch/netplay.cpp:1642`.

The entire handler body is commented out (`/* ... */`).  This was a P2P IP-list feature
where the server would send a list of nearby players' IPs and the client would directly
connect to each.  The feature was abandoned; the handler is now a complete no-op (`break`
only).  The original code is visible in the comment block at lines 1643–1684 of
`src/network/dispatch/netplay.cpp`.

### smTRANSCODE_CONTINUEDATA (0x48471004)

`case smTRANSCODE_CONTINUEDATA:` at `src/server/OnSever.cpp:21223`

Server handler is also a no-op (`break` with comment "request to continue area data").

The client still constructs and sends this packet in the commented-out `PLAYLIST` handler
(`src/network/dispatch/netplay.cpp:1681`):
```cpp
TempBuff[1] = smTRANSCODE_CONTINUEDATA;
pData->smMySock->Send( TransBuff, TempBuff[0], TRUE );
```
But since `PLAYLIST` handling is commented out, this path is never reached.

### smTRANSCODE_IPLIST (0x48471000)

`src/server/OnSever.cpp:25891`:
```cpp
ListBuff[1] = smTRANSCODE_IPLIST;
```
The function `rsGetIPList()` builds a list of connected clients' IPs but the client
receives this opcode with no handler (falls through the switch).  Dead code.

---

## 14. smTRANSCODE_ADD_STARTPOSI / DEL_STARTPOSI (0x48470060/61)

### Overview

Admin-only packets that add or remove NPC/monster spawn points in the current field.
Gate: `lpPlayInfo->AdminMode >= 3`.

### Payload — `smTRANS_COMMAND`

| Field | Meaning |
|-------|---------|
| `LParam` | X coordinate of spawn point (fixed-point) |
| `WParam` | Z coordinate of spawn point (fixed-point) |
| `SParam` | `TRUE` (always set to 1) |

### Client Senders

- `SendAddStartPoint( int x, int z )` at `src/network/dispatch/netplay.cpp:7041` → `smTRANSCODE_ADD_STARTPOSI`
- `SendDeleteStartPoint( int x, int z )` at `src/network/dispatch/netplay.cpp:7059` → `smTRANSCODE_DEL_STARTPOSI`

Socket: `GetAreaServerSock()` (returns the area server socket for the player's current zone).

### Server Receivers

`case smTRANSCODE_ADD_STARTPOSI:` at `src/server/OnSever.cpp:21270`
`case smTRANSCODE_DEL_STARTPOSI:` at `src/server/OnSever.cpp:21286`

Both call `FindStageField( x, z )` to locate the map cell, then `lpStgArea->AddStartPoint()`
or `DeleteStartPoint()` and `SendStartPointFlag()`.

---

## 15. smTRANSCODE_ADD_NPC / DEL_NPC (0x48470070/71)

### Overview

Admin-only packets that place or remove a fixed NPC character in the world.
Gate: `lpPlayInfo->AdminMode >= 3`.

### Payload — `smTRNAS_PLAYERINFO`

Full `smTRNAS_PLAYERINFO` struct (see section 10).  For `ADD_NPC`, `smCharInfo.State = 0`
(NPC state) and `szModelName2` is overwritten with `NpcSelectedName`.
Life/Mana set to 100 each.

### Client Senders

- `SendAdd_Npc( smCHAR *lpCharSample, int state )` at `src/network/dispatch/netplay.cpp:7089` → `smTRANSCODE_ADD_NPC`
- `SendDelete_Npc( smCHAR *lpCharSample )` at `src/network/dispatch/netplay.cpp:7125` → `smTRANSCODE_DEL_NPC`

Socket: `GetAreaServerSock()` for add; `GetServerSock(lpCharSample->ServerCode)` for delete.

### Server Receivers

`case smTRANSCODE_ADD_NPC:` at `src/server/OnSever.cpp:21302`
`case smTRANSCODE_DEL_NPC:` at `src/server/OnSever.cpp:21314`

Both call `FindStageField( x, z )` then `lpStgArea->AddCharInfoFixed()` or
`DeleteCharInfoFixed()`.

---

## 16. smTRANSCODE_OPENMONSTER (0x48470039)

### Overview

Admin-triggered special-monster spawn.  Used for event boss encounters (e.g., kid-monster
events, SoD crystal-guard monsters).

### Payload — `smTRANS_CHAR_COMMAND` (`src/network/protocol/smPacket.h:1834–1844`)

| Offset | Type | Field | Meaning |
|--------|------|-------|---------|
| 0 | `int` | `size` | `sizeof(smTRANS_CHAR_COMMAND)` |
| 4 | `int` | `code` | `smTRANSCODE_OPENMONSTER` = `0x48470039` |
| 8 | `int` | `LParam` | Set to 0 by the client sender |
| 12 | `int` | `WParam` | `State` — index into `smConfig.szCmdOpenMonster[]` for monster name lookup |
| 16 | `int` | `SParam` | Set to 0 by the client sender |
| 20 | `char[32]` | `szName` | Monster name string (EUC-KR), from `szCmdOpenMonster[State]` |

`smTRANS_CHAR_COMMAND` has no `EParam` field (unlike `smTRANS_COMMAND`).  When the server
itself builds this packet internally for SoD crystal-guard events, it may use a different
struct or overlay.

### Client Sender

`SendOpenMonster( int State )` at `src/network/dispatch/netplay.cpp:7188`.  Sets `WParam = State`,
`LParam = 0`, `SParam = 0`, then copies the monster name into `szName` from
`smConfig.szCmdOpenMonster[State]` (falls back to `szCmdOpenMonster[State]` if config
entry is empty).  Socket: `GetAreaServerSock()`.

### Server Receiver

`case smTRANSCODE_OPENMONSTER:` at `src/server/OnSever.cpp:24490`

The server casts the buffer to `smTRANS_COMMAND` (note: `smTRANS_COMMAND` has `EParam`
whereas the client sends `smTRANS_CHAR_COMMAND` which does not — the `EParam` read by the
server falls on `szName[0:3]` bytes).  Server dispatch switch at `src/server/OnSever.cpp:24494`:
- `EParam == 0` (szName starts with `\0`): `rsOpenKidMonster(lpPlayInfo, lpTransCommand, 0)`
- `EParam == 100`: `rsOpenSODGuardMonster(lpPlayInfo, lpTransCommand, 0)`
- `EParam == 101`: `rsOpenSODGuardMonster(lpPlayInfo, lpTransCommand, 4)`

The server also auto-sends `smTRANSCODE_OPENMONSTER` itself to trigger SoD crystal events
at `src/server/OnSever.cpp:36008` and `36094`.

---

## 17. Heartbeat / Keepalive Packets

### Client-Side Sender

All heartbeats are sent from `TransCheckNetwork()` at `src/network/dispatch/netplay.cpp:7394`.
Triggered every 512 game frames (`PlayCounter & 0x1FF == 0`, `src/network/dispatch/netplay.cpp:6326–6329`).

### smTRANSCODE_CHECK_NETSTATE (0x4847008B)

**C→S**, to `smWsockServer`.

Payload: `smTRANS_COMMAND` (24 bytes).

| Field | Value / Meaning |
|-------|----------------|
| `WParam` | Current game time (adjusted to server epoch) |
| `LParam` | `dwCheckNetCount` (rolling counter) |
| `SParam` | `0` |
| `EParam` | `0` |

Server handler (`case smTRANSCODE_CHECK_NETSTATE` in `src/server/OnSever.cpp`, shared with
`CHECK_NETSTATE2`):
1. Send server notices if pending.
2. If no experience/money report arrived for more than 2 minutes (non-`_SERVER_MODE_OLD`),
   schedule a disconnect in 20 s and stop.
3. Otherwise reply via `Send2` with `SParam` = server tick and `LParam/WParam/EParam` = 0.

### smTRANSCODE_CHECK_NETSTATE2 (0x4847008E)

**C→S**, to `smWsockDataServer`.  Same payload as NETSTATE.

Server echoes `smTRANSCODE_CHECK_NETSTATE20` (0x5047008E) back with `LParam = TRUE`.

### smTRANSCODE_CHECK_NETSTATE3 (0x4847008F)

**C→S**, to `smWsockUserServer`.  Server sets `rsRecvUserServer = TRUE` on client side.

### smTRANSCODE_CHECK_NETSTATE4 (0x48470090)

**C→S**, to `smWsockExtendServer`.  Sets `rsRecvExtendServer = TRUE`.

### smTRANSCODE_CHECK_NETSTATE5 (0x48470091)

**C→S**, to `lpWSockServer_Area[cnt]` (area server).  Carries `EParam = (DWORD)lpWSockServer_Area[cnt]`
so the server can identify which area socket was probed.

### Client Deadlock Detection

If any server socket fails to reply within `DEADLOCK_CHECK_LIMIT_TIME` ms, the client
sets `DisconnectFlag` and reconnects.  Values are defined in `src/network/dispatch/netplay.cpp` but not
exported; they are approximately 60–90 seconds.

### Server-Side Outgoing Heartbeat

The server does **not** use the same CHECK_NETSTATE codes to initiate heartbeats.
Instead, it echoes the client's heartbeat modified, as described above.

---

## 18. Packet Encryption Layer

Packet-level encryption applies only to **damage and combat packets** sent via the
`smTRANSCODE_ENCODE_PACKET` wrapper.  World-state and
movement packets are sent in the clear (no wrapper), which is why they appear in the
early loading-gate exclusion list (`src/network/dispatch/netplay.cpp:1540–1548`): movement packets are
simply dropped during initial loading.

### XOR Stream Cipher

Controlled by `#ifdef _PACKET_PASS_XOR` in `src/network/transport/smwsock.cpp`. The macro is
defined unconditionally as **0xED** in `src/Language/language.h` (included through
`smwsock.h`), so the XOR is **active** on client and server: `EncodePacket`/`DecodePacket`
XOR 0xED into the `bNear` feedback byte, and `bEncXor`/`bDecXor` (used by
`EncodePacket2`/`DecodePacket2`) are initialised to the same value. The value 0x33 appears
only in the commented-out `zEncodePacket`/`zDecodePacket` code.

### Encode Packet Format

With `dwEncPacketCode == smTRANSCODE_ENCODE_PACKET` (0x80010000), the transport
layer wraps the plaintext (`smTRANSCODE_ENCODE_PACKET2`, 0x90010000, is a reserved
wrapper code the current client and server do not use):

| Offset | Field | Meaning |
|--------|-------|---------|
| 0 | `int size` | `plaintext_size + 8` |
| 4 | `int key` | `(dwKey<<16) | (wTotal & 0xFFFF)` |
| 8 | `DWORD sKey` | `(dwKey<<16) | (PacketCnt & 0xFFFF)` |
| 12 | `BYTE[size-12]` | Encrypted payload |

`src/network/transport/smwsock.cpp:2636–2674` (`EncodePacket`), `src/network/transport/smwsock.cpp:2677–2725` (`DecodePacket`).

The client validates the 16-bit checksum in `key & 0xFFFF` and rejects replayed packets
using a rolling counter (`EncPacketRecvCount`).  Duplicate counter values are rejected
via `CheckEncRecvPacket()`.

**World-state packets are never wrapped** — only `smTRANSCODE_ATTACK_DAMAGE`,
`smTRANSCODE_RANGE_DAMAGE`, and similar combat packets use the encoded envelope.

---

## 19. Timing and Send Intervals

| Event | Interval | Mechanism | Source |
|-------|----------|-----------|--------|
| Client position keepalive (`POSITION`) | ~1 Hz (every 70 frames) | `(PlayCounter - Ts_LastSendCounter) > PLAYSERVER_SENDCOUNTER (70)` | `src/game/actors/character.h:39`, `src/network/dispatch/netplay.cpp:6246` |
| Client motion update (`TRANSPLAYDATA`) | ~1.1 Hz when moving; `< 400 ms` minimum gap | `(PlayBuffCnt & 0x3F) == 0` and `dwTime > 400 ms` | `src/network/dispatch/netplay.cpp:6271–6294` |
| Heartbeat (`CHECK_NETSTATE`) | Every 512 frames | `PlayCounter & 0x1FF == 0` | `src/network/dispatch/netplay.cpp:6326–6329` |
| Server monster state rebuild | Every 64 server frames | `(srAutoPlayCount & 0x3F) == 0` | `src/server/OnSever.cpp:9449` |
| Server group broadcast (monsters) | Each active-player loop iteration | called from `srAutoTransPlay()` | `src/server/OnSever.cpp:10298+` |
| Server group broadcast (players) | Each active-player loop iteration | called alongside monster broadcast | same |
| `dwRecvTimePlayBuff` 4-min timeout | 4 × 60 × 1000 ms | triggers `DisconnectUser` if no `POSITION` or `TRANSPLAYDATA` received | `src/server/OnSever.cpp:21199–21203`, `21668–21672` |

### Network Quality (`NetScoopTime`)

The client uses `smConfig.NetworkQuality` (0–3) to set `NetScoopTime`:

| Quality | NetScoopTime |
|---------|-------------|
| 0 | 3000 ms |
| 1 | 2000 ms (default) |
| 2 | 1000 ms |
| 3 | 5000 ms (plus turbo receive mode) |

`src/network/dispatch/netplay.cpp:6210–6224`.

---

## 20. Anti-Cheat Validation in Movement Packets

### POSITION Packet Checks (server, `src/server/OnSever.cpp:21209–21211`)

```
if (Hp[0] < 0 || Hp[0] > (Hp[1] << 1))  → DisconnectUser()
```

HP must be non-negative and ≤ 2× maximum HP.

### TRANSPLAYDATA Packet Checks (server, `src/server/OnSever.cpp:21694–21696`)

Same HP range check.  Additionally, `bUpdateInfo[0]` divergence triggers repeated
`GETPLAYERINFO` requests; if it exceeds 50 consecutive divergences
(`UpdateInfo_WarnigCounter > 50`) the server logs a hack event.

### POSITION 4-Minute Timeout

If either `POSITION` or `TRANSPLAYDATA` has not been received for 4 minutes
(`4 * 60 * 1000 ms`), the server calls `DisconnectUser()`.

### TRANSPLAYDATA PlayBuffCnt Limit

`PlayBuffCnt >= 32` on a received `smTRANS_PLAYDATA` is treated as malformed
and dropped (`break` without processing): `src/server/OnSever.cpp:21582`.

### Macro Detection

Server tracks `Macro_PosX/PosZ` and `dwMacroTime`.  If the character moves less than
80 world units for an extended period (`src/server/OnSever.cpp:21646–21660`), or if
`Macro_AngY` never changes, a macro flag is triggered internally.  The specific
disconnect condition is not in this code path but is referenced elsewhere.

### Field Boundary Check (`rsCheckPlayField`)

Called after extracting position from `TRANSPLAYDATA`
(`src/server/OnSever.cpp:21643`).  Validates the character is inside a legal play field.
The check is controlled by `rsServerConfig.CheckPlayField`.

### Time-Sync Anti-Cheat (CHECK_NETSTATE)

The `smTRANSCODE_CHECK_NETSTATE`/`CHECK_NETSTATE2` handler in `src/Server/OnSever.cpp`
does not compare clocks. It sends pending server notices, and (unless `_SERVER_MODE_OLD`)
schedules a disconnection 20 seconds later when the player's last exp/money check is more
than 2 minutes old. Otherwise it echoes the command back with `SParam = dwTime` (server
time) and `WParam`/`LParam`/`EParam` cleared.

---

## 21. Sequencing Diagram

```
CLIENT                              GAME SERVER (smWsockServer)
  |                                      |
  |-- PLAYERINFO ----------------------->|  (initial spawn / re-entry)
  |<-- CONNECTED (dwObjectSerial, time) --|
  |<-- AREA_SERVER_MAP (if areas) --------|
  |                                      |
  |-- POSITION (every ~1 s) ----------->|  position keepalive
  |                                      |  server: update Position, validate HP
  |                                      |
  |-- TRANSPLAYDATA (every ~64 frames)->|  full motion to USER SERVER
  |   (→ smWsockUserServer)              |  server: store in srPlayBuff[]
  |                                      |
  |<-- PLAYDATAGROUP (monster tick) ----|  server fans-out monster states
  |    [smPLAYDATA blobs x N]            |
  |<-- PLAYDATAGROUP (player tick) -----|  server fans-out other-player states
  |    [smTRANS_PLAYDATA blobs x M]      |  pulled from srPlayBuff[]
  |                                      |
  |-- CHECK_NETSTATE (every ~7s) ------>|
  |<-- CHECK_NETSTATE (echo, modified) --|
  |                                      |
  |<-- WARPFIELD (event/admin) ---------|  teleport to new field
  |                                      |
  |-- POSITION (at new field) ---------->|
  |...                                   |

AREA SERVER transitions (when AreaServerMode):
  |-- ADD_STARTPOSI / ADD_NPC ---------->| area server (admin)
  |-- OPENMONSTER ----------------------->| area server (admin/event)
  |-- DEL_STARTPOSI / DEL_NPC --------->| area server (admin)
```

---

*All opcode hex values, struct field offsets and file:line citations verified against
`src/network/protocol/smPacket.h`, `src/network/dispatch/netplay.cpp`, `src/game/actors/character.cpp`, `src/game/actors/character.h`,
`src/server/OnSever.cpp`, `src/network/transport/smwsock.cpp`, `src/network/transport/smwsock.h`, `smType.h` (removed; now `src/core/GameUnits.h`),
and `src/app/config/NetType.h`.*
