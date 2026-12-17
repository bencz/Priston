# Opcode Master Reference — All `smTRANSCODE_*` Constants

> **Navigation:** [protocol-packets.md](protocol-packets.md) | [client-netplay.md](client-netplay.md) | [server-architecture.md](server-architecture.md)
>
> This document is the **jump-table index** for every opcode defined in `src/network/protocol/smPacket.h`. For field-level struct detail on major packets see [protocol-packets.md](protocol-packets.md). All hex values are verified against `src/network/protocol/smPacket.h` lines cited. Client handler lines are in `src/network/dispatch/netplay.cpp`; server handler lines are in `src/server/OnSever.cpp` unless noted. Game text is EUC-KR Korean; comment translations are approximate.

---

## 1. Wire Format Recap

Every packet begins with two `int` fields at offset 0:

```
[0] int  size  – total byte length including this 8-byte header
[1] int  code  – smTRANSCODE_* opcode (32-bit, little-endian)
```

Maximum logical packet size: `TRANS_BUFF_SIZE = 4096` (`src/network/protocol/smPacket.h:498`).

Encrypted wrapper packets replace `code` with `0x80010000` (`ENCODE_PACKET`); `0x90010000` (`ENCODE_PACKET2`) is a reserved wrapper code the current client and server do not use. The client dispatcher at `src/network/dispatch/netplay.cpp:1572` detects the high 16 bits and decodes before dispatching. Unencrypted `PUTITEM` and `ADDEXP` are silently dropped at `src/network/dispatch/netplay.cpp:1535`.

---

## 2. Numbering Scheme

The 32-bit opcode space uses the high 16 bits as a **namespace prefix**:

| High 16 bits | Hex prefix | Usage |
|---|---|---|
| `0x4840` | `0x48400000` | One-off system broadcast (`SYSTEM`) |
| `0x4847` | `0x48470xxx` | Core game-server ↔ client messages (sub-range by low byte groups) |
| `0x4847` | `0x48471xxx` | Chat / position / player-list |
| `0x4847` | `0x48478xxx` | Extended effects / control / anti-cheat (0x8xxx–0xAxxx sub-range) |
| `0x4847` | `0x48479xxx` | Clan / force-orb / keep-skill effects |
| `0x4848` | `0x48480010` | Record-trade (data-server) |
| `0x5032` | `0x50320xxx` | Extended data-server / premium / crafting messages |
| `0x5032` | `0x50321xxx`–`0x50323xxx` | Anti-cheat / damage encode / client-function check |
| `0x5032` | `0x50324xxx`–`0x50326xxx` | Area-server map / smelting / manufacture / misc |
| `0x5047` | `0x5047xxxx` | Secondary admin / secondary heartbeat |
| `0x3800` | `0x38000000` | Billing / OpenLive only |
| `0x8001` | `0x80010000` | Encrypted-packet wrapper v1 |
| `0x9001` | `0x90010000` | Encrypted-packet wrapper v2 (per-session XOR) |

Within the `0x4847_00xx` block, sub-groups are:

| Low byte range | Category |
|---|---|
| `0x00–0x0F` | Session / character movement |
| `0x10–0x18` | Play data (motion) |
| `0x20–0x39` | Character info / combat |
| `0x40–0x7F` | Items / NPC / trade |
| `0x80–0xBF` | Record / login |
| `0xA0–0xAF` | Party |
| `0xB0–0xBF` | Pets |
| `0xC0` | Server info |
| `0xD0–0xD8` | Healing / buffs |
| `0xE0–0xF0` | Network quality / control |

---

## 3. Opcode Master Table

Columns:
- **Opcode name** — C preprocessor constant from `src/network/protocol/smPacket.h`
- **Hex** — 32-bit value (verified)
- **Category** — functional group
- **Direction** — `C→S` client-to-server, `S→C` server-to-client, `S↔S` inter-server, `C↔S` bidirectional same opcode, `→D` to data-server leg
- **Payload struct** — primary struct or "smTRANS_COMMAND" for generic 4-int command; see [protocol-packets.md](protocol-packets.md) for field tables
- **Client handler** — `netplay.cpp` line of `case` (or `—` if server-only/send-only on client)
- **Server handler** — `OnSever.cpp` line of `case` (or file:line if elsewhere)

### 3.1 Encrypted-Packet Wrappers

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_ENCODE_PACKET` | `0x80010000` | Crypto wrapper | C↔S | Raw inner packet (XOR v1) | netplay.cpp:1573 (detect) | OnSever.cpp:21042 (detect) |
| `smTRANSCODE_ENCODE_PACKET2` | `0x90010000` | Crypto wrapper (reserved, unused) | — | — | netplay.cpp (detected and dropped) | — (not decoded) |

### 3.2 System / Connection Management

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_OPENLIVE` | `0x38000000` | Billing | C→Login | `_PACKET` (OpenLive billing struct) | HoLogin.cpp (login flow) | OnSever.cpp:25533 |
| `smTRANSCODE_SYSTEM` | `0x48400000` | System | S→C | `rsUSER_LIST_TOP10` or raw DWORD broadcast | — | OnSever.cpp:21069 |
| `smTRANSCODE_CONNECTED` | `0x48470080` | System/connect | S→C | `smTRANS_COMMAND` (WParam=dwObjectSerial, LParam=connect time) | netplay.cpp:~2560 (via HoRecvMessage) | — (sent by server) |
| `smTRANSCODE_RECORDDATA` | `0x48470081` | Character/record | S→C | Record data blob | record.cpp (recv side) | OnSever.cpp:21711 (relay from DataServer) |
| `smTRANSCODE_GETRECORDDATA` | `0x48470082` | Character/record | C→S | `smTRANS_CHAR_COMMAND` (szName=char name) | netplay.cpp:~5450 (send) | OnSever.cpp:22171 |
| `smTRANSCODE_FAILRECORDDATA` | `0x48470083` | Character/record | S→C | `smTRANS_COMMAND` | HoLogin.cpp (recv) | — |
| `smTRANSCODE_RECORDRESULT` | `0x48470084` | Character/record | S→C | `smTRANS_COMMAND` | HoLogin.cpp (recv) | — |
| `smTRANSCODE_ID_GETUSERINFO` | `0x48470085` | Character/record | C→S | `smTRANS_CHAR_COMMAND2` (szId+szName) | netplay.cpp:~5460 (send) | OnSever.cpp:22709 |
| `smTRANSCODE_ID_SETUSERINFO` | `0x48470086` | Character/record | S→C | `smTRANS_CHAR_COMMAND2` | record.cpp:~send | — |
| `smTRANSCODE_DELRECORDDATA` | `0x48470087` | Character/record | C↔S | `smTRANS_CHAR_COMMAND2` | HoLogin.cpp (send), netplay.cpp (result) | OnSever.cpp |
| `smTRANSCODE_INSRECORDDATA` | `0x48470088` | Character/record | C→S | `smTRANS_CHAR_COMMAND` | HoLogin.cpp:2216 (send) | OnSever.cpp:22788 |
| `smTRANSCODE_ISRECORDDATA` | `0x48470089` | Character/record | C→S | `smTRANS_CHAR_COMMAND2` | HoLogin.cpp (send) | OnSever.cpp:22844 |
| `smTRANSCODE_VERSION` | `0x4847008A` | System/connect | S→C | `smTRANS_COMMAND` (WParam=version) | HoLogin.cpp (recv) | — (sent at login) |
| `smTRANSCODE_CHECK_NETSTATE` | `0x4847008B` | System/heartbeat | C↔S | `smTRANS_COMMAND` | netplay.cpp:~6327 (send) | OnSever.cpp:23964 |
| `smTRANSCODE_ADMINMODE` | `0x4847008C` | Admin/control | C→S | `smTRANS_COMMAND` (WParam=admin level) | netplay.cpp (send) | OnSever.cpp:24230 |
| `smTRANSCODE_SET_OBJSERIAL` | `0x4847008D` | System/connect | — | `smTRANS_COMMAND` (WParam=serial) | none | none: no client sends it and the server ignores it (a client must not choose its serial) |
| `smTRANSCODE_CHECK_NETSTATE2` | `0x4847008E` | System/heartbeat | C↔S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:23964 (fall-through) |
| `smTRANSCODE_CHECK_NETSTATE3` | `0x4847008F` | System/heartbeat | C↔S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:23964 (fall-through) |
| `smTRANSCODE_CHECK_NETSTATE4` | `0x48470090` | System/heartbeat | C↔S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:23964 (fall-through) |
| `smTRANSCODE_CHECK_NETSTATE5` | `0x48470091` | System/heartbeat | C↔S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:23964 (fall-through) |
| `smTRANSCODE_FAILCONNECT` | `0x48470023` | System/connect | S→C | `smTRANS_COMMAND` (WParam=reason) | HoLogin.cpp (recv via HoRecvMessage) | — |
| `smTRANSCODE_CLOSECLIENT` | `0x484700E6` | System/connect | S→C | `smTRANS_COMMAND` | netplay.cpp (recv, disconnect) | — (sent by server) |
| `smTRANSCODE_SAVECLIENT` | `0x484700E8` | System/control | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | — |
| `smTRANSCODE_CHECKIP` | `0x484700E7` | Anti-cheat | S→C | `smTRANS_CHAR_COMMAND` (szName=IP) | netplay.cpp (recv) | OnSever.cpp:24748 |
| `smTRANSCODE_SERVER_INFO` | `0x484700C0` | System/connect | S→C | `TRANS_SERVER_LIST` | netplay.cpp (recv, populate server list) | — |
| `smTRANSCODE_PROCESSINFO` | `0x484700E4` | Anti-cheat | C→S | `TRANS_CHATMESSAGE` (dwObjectSerial=checksum, szMessage=exe path) | — (send helper) | OnSever.cpp:21074 |
| `smTRANSCODE_NETWORK_QUALITY` | `0x484700E0` | System/diag | C→S | `smTRANS_COMMAND` (LParam=quality metric) | netplay.cpp (send) | — (logged) |
| `smTRANSCODE_CHECK_NETSTATE20` | `0x5047008E` | System/heartbeat | C↔S | `smTRANS_COMMAND` | netplay.cpp (send) | UNVERIFIED |
| `smTRANSCODE_ADMINMODE2` | `0x5047108C` | Admin/control | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:24231 (fall-through with ADMINMODE) |
| `smTRANSCODE_CHECK_ADMINMODE` | `0x503220A0` | Admin/control | GS→DS | `smTRANS_COMMAND` | OnSever.cpp (relay) | OnSever.cpp |
| `smTRANSCODE_ADMINMODE_GRANT` | `0x503220A1` | Admin/control | S→C | `smTRANS_COMMAND` (WParam=TRUE) | OnSever.cpp `rsGrantAdminMode` | netplay.cpp `ApplyAdminModeGrant` |

### 3.3 World / Movement / Position

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_IPLIST` | `0x48471000` | World/pos (OBSOLETE) | S→C | `TRANS_AREAINFO_HEADER` + `TRANS_IPLIST[]` | netplay.cpp:1642 (commented-out no-op) | — |
| `smTRANSCODE_POSITION` | `0x48471002` | World/pos | C→S | `TRANS_PLAYPOS` (`rsPLAYPOS` + `Hp[2]`) | netplay.cpp:4464 (send) | OnSever.cpp:21171 |
| `smTRANSCODE_PLAYLIST` | `0x48471003` | World/pos (OBSOLETE) | S→C | `TRANS_AREAINFO_HEADER` | netplay.cpp:1642 (no-op) | — |
| `smTRANSCODE_CONTINUEDATA` | `0x48471004` | World/session | C→S | Minimal `{size, code}` | netplay.cpp (send in PLAYLIST handler stub) | OnSever.cpp:21223 |
| `smTRANSCODE_PLAYDATA1` | `0x48470010` | World/motion | S→C | `smPLAYDATA` (one-frame snapshot) | netplay.cpp:1911 | OnSever.cpp (send) |
| `smTRANSCODE_PLAYDATA2` | `0x48470011` | World/motion | S→C | `smPLAYDATA2` (two-frame) | netplay.cpp:1911 (fall-through) | OnSever.cpp (send) |
| `smTRANSCODE_PLAYDATA3` | `0x48470012` | World/motion | S→C | `smPLAYDATA3` (three-frame) | netplay.cpp:1911 (fall-through) | OnSever.cpp (send) |
| `smTRANSCODE_TRANSPLAYDATA` | `0x48470013` | World/motion | S→C | `smTRANS_PLAYDATA` (HP + event flags) | netplay.cpp:21574 client; OnSever.cpp:21574 server | OnSever.cpp:21574 |
| `smTRANSCODE_PLAYDATAGROUP` | `0x48470014` | World/motion | S→C | `smPLAYDATA_GROUP` header + variable payload blocks | netplay.cpp:1716 | OnSever.cpp (send) |
| `smTRANSCODE_PLAY_COMMAND` | `0x48470018` | World/motion | S→C | `smTRANS_COMMAND` (appended after PLAYDATAGROUP) | netplay.cpp:1812 (inline within PLAYDATAGROUP handler) | OnSever.cpp (send) |
| `smTRANSCODE_WARPFIELD` | `0x48470040` | World/pos | S→C | `smTRANS_COMMAND` (LParam=field code) | netplay.cpp:2806 | OnSever.cpp (send) |
| `smTRANSCODE_ADD_STARTPOSI` | `0x48470060` | Admin/world | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:21270 (fall-through) |
| `smTRANSCODE_DEL_STARTPOSI` | `0x48470061` | Admin/world | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:21270 (fall-through) |
| `smTRANSCODE_ADD_NPC` | `0x48470070` | Admin/world | C→S | `smTRNAS_PLAYERINFO` | netplay.cpp (send) | OnSever.cpp:21302 |
| `smTRANSCODE_DEL_NPC` | `0x48470071` | Admin/world | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:21302 (fall-through) |
| `smTRANSCODE_ADMIN_COPYCHAR` | `0x48470062` | Admin/world | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | UNVERIFIED |
| `smTRANSCODE_AREA_SERVER_MAP` | `0x50324000` | World/session | S→C | `TRANS_SEVER_MAP` (IP array, up to `SERVER_MAP_MAX=64`) | netplay.cpp (recv, populate area server map) | OnSever.cpp (send) |

### 3.4 Character Info / Player State

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_PLAYERINFO` | `0x48470020` | Character | S→C | `smTRNAS_PLAYERINFO` (full `smCHAR_INFO` + pos + state) | netplay.cpp:1687 | OnSever.cpp:21410 |
| `smTRANSCODE_GETPLAYERINFO` | `0x48470021` | Character | C→S | `smTRANS_COMMAND` (WParam=dwObjectSerial) | netplay.cpp:~1797 (send) | OnSever.cpp:21227 |
| `smTRANSCODE_FAILCONNECT` | `0x48470023` | System/connect | S→C | `smTRANS_COMMAND` | (see §3.2) | — |
| `smTRANSCODE_PLAYERINFO2` | `0x48470032` | Character | C→S | `smTRNAS_PLAYERINFO` | netplay.cpp:4530 (send) | OnSever.cpp:21511 |
| `smTRANSCODE_PLAYERINFO_Q` | `0x4847004C` | Character | S→C | `smTRNAS_PLAYERINFO_QUICK` (compact; first 192 or 368 bytes of `smCHAR_INFO`) | netplay.cpp:1705 | OnSever.cpp (send) |
| `smTRANSCODE_UPDATE_CINFO` | `0x48470038` | Character | C→S | `smTRANS_COMMAND` (WParam=update flag) | netplay.cpp (send) | OnSever.cpp:24436 |
| `smTRANSCODE_CLIENTINFO` | `0x50321000` | Character/system | C→S | `smTRANS_COMMAND` (LParam=OS, WParam=version, SParam=module count) | netplay.cpp (send) | OnSever.cpp:25358 |

### 3.5 Combat / Attack

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_ATTACKDATA` | `0x48470030` | Combat | C→S→C | `TRANS_ATTACKDATA` — MUST be encrypted; dropped if not | netplay.cpp:1907 | OnSever.cpp:21242 |
| `smTRANSCODE_ATTACKDATA2` | `0x50322040` | Combat | C→S→C | `TRANS_ATTACKDATA2` (distinct struct — see protocol-packets.md) | netplay.cpp:1889 | OnSever.cpp (relayed from Svr_Damge) |
| `smTRANSCODE_SKIL_ATTACKDATA` | `0x48470035` | Combat/skill | C→S | `TRANS_SKIL_ATTACKDATA` (up to 42 target serials) | — (send only) | OnSever.cpp:21247 |
| `smTRANSCODE_SKIL_ATTACKUSER` | `0x4847004E` | Combat/skill | C→S | `TRANS_SKIL_ATTACKDATA` (player targets) | — (send only) | OnSever.cpp:21264 |
| `smTRANSCODE_ATTACK_DAMAGE` | `0x50322000` | Combat | S→C | `smTRANS_COMMAND` | OnSever.cpp:21253 (recv from client via Svr_Damge) | OnSever.cpp:21253 |
| `smTRANSCODE_RANGE_DAMAGE` | `0x50322010` | Combat | S→C | `smTRANS_COMMAND` | OnSever.cpp:21258 (recv) | OnSever.cpp:21258 |
| `smTRANSCODE_ATTACK_RESULT` | `0x50322020` | Combat | S→C | `smTRANS_COMMAND` | netplay.cpp:3734 | Svr_Damge.cpp (send) |
| `smTRANSCODE_DISP_DAMAGE` | `0x50322030` | Combat | S→C | `smTRANS_COMMAND` | netplay.cpp:3741 | Svr_Damge.cpp (send) |
| `smTRANSCODE_ADDEXP` | `0x48470031` | Combat/XP | S→C | `TRANS_ADD_EXP` (40 bytes: `dwObjectSerial`, `Reserved`, `std::int64_t Exp`, `Protect`, `ExpOutCode`) — MUST be encrypted | netplay.cpp:2518 | OnSever.cpp:9126–9187 (solo send), PartySever.cpp:488–567 (party killer) |
| `smTRANSCODE_ADDEXP_PARTY` | `0x48470029` | Combat/XP | S→C | `TRANS_ADD_EXP` (40 bytes, same layout) | netplay.cpp:2519 (fall-through) | PartySever.cpp:488–567 (non-killer members) |
| `smTRANSCODE_ATTACK_SLASH_LIST` | `0x503220E0` | Combat | S→C | `smTRANS_COMMAND` (list of char serials in slash AoE) | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_FIX_ATTACK` | `0x48478700` | Combat/anti-cheat | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:24981 |
| `smTRANSCODE_DEAD_PLAYER` | `0x48478800` | Combat | S→C | `smTRANS_COMMAND` (WParam=victim serial) | netplay.cpp:3587 | OnSever.cpp (send) |
| `smTRANSCODE_DEAD_USER` | `0x50320E00` | Combat | C→S | `smTRANS_COMMAND` | — (send only) | OnSever.cpp:25315 |
| `smTRANSCODE_PLAYERKILLING` | `0x48470059` | Combat/PK | C→S | `smTRANS_COMMAND` (from the victim: WParam=killer serial, LParam=victim serial) | netplay.cpp:8895 `PlayerKilling()` (send); netplay.cpp:3129 has a receive case (`DeadPlayerExp`), but the only server sender, `rsSend_PlayerKilling()`, is never called | OnSever.cpp:23600 → `rsLogPlayerKilling()` (appends to `PK_LOG` when WParam names a connected player) |
| `smTRANSCODE_REC_DAMAGEDATA` | `0x50320800` | Combat/audit | C→S | `smTRANS_COMMAND` (damage history for audit) | netplay.cpp (send — multiple call sites ~8-10k range) | OnSever.cpp:25225 |
| `smTRANSCODE_SUCCESS_EVATION` | `0x50320A50` | Combat | S→C | `smTRANS_COMMAND` | netplay.cpp (AddTimeEffect call) | Svr_Damge.cpp (send) |
| `smTRANSCODE_LIMIT_DAMAGE` | `0x50322050` | Combat/anti-cheat | S→C | `smTRANS_COMMAND` (WParam=min, SParam=max damage cap) | netplay.cpp (recv) | OnSever.cpp:25374 |
| `smTRANSCODE_WARNING_BLINK_ATT` | `0x50321010` | Combat/anti-cheat | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25551 |

### 3.6 Skills / Buffs

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_SKILL_MENU` | `0x48470045` | Skill | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_CANCEL_SKILL` | `0x50320A10` | Skill | C↔S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:25290 |
| `smTRANSCODE_PROCESS_SKILL` | `0x50320A20` | Skill | C→S | `smTRANS_COMMAND` | — (send only) | OnSever.cpp:25257 |
| `smTRANSCODE_PROCESS_SKILL2` | `0x50320A30` | Skill | C→S | `smTRANS_COMMAND` | — (send only) | OnSever.cpp:25262 |
| `smTRANSCODE_PROCESS_CLAN_SKILL` | `0x50320A35` | Skill/clan | C→S | `smTRANS_COMMAND` | — (send only) | OnSever.cpp:24457 |
| `smTRANSCODE_UPDATEL_SKILL` | `0x50320A40` | Skill | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:25295 |
| `smTRANSCODE_WARNING_SKILL` | `0x50322080` | Skill/anti-cheat | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25478 |
| `smTRANSCODE_PARTY_SKILL` | `0x50320A00` | Skill/party | C→S | `TRANS_PARTY_SKILL` (`dwSkillCode`, `Point`, params, up to 8 party member serials) | netplay.cpp (send) | OnSever.cpp:25252 |
| `smTRANSCODE_HEALING` | `0x484700D2` | Skill/heal | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:24962 (relay from Svr_Damge) |
| `smTRANSCODE_HOLYMIND` | `0x484700D3` | Skill/heal | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:24975 (relay) |
| `smTRANSCODE_GRAND_HEALING` | `0x484700D4` | Skill/heal | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:24968 (relay) |
| `smTRANSCODE_VAMPRIC_CUSPID` | `0x484700D6` | Premium/skill | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | Svr_Damge.cpp (send) |
| `smTRANSCODE_VAMPRIC_CUSPID_EX` | `0x484700D7` | Premium/skill | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | Svr_Damge.cpp (send) |
| `smTRANSCODE_MANA_RECHARGING` | `0x484700D8` | Premium/skill | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | Svr_Damge.cpp (send) |
| `smTRANSCODE_TALARIA` | `0x484700DC` | Skill | S→C | `smTRANS_COMMAND` (WParam 1 start / 2 end, LParam point) | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_VIRTURAL_POTION` | `0x50320B00` | Skill/buff | S→C | `smTRANS_COMMAND` (LParam=life/mana/stamina amounts) | netplay.cpp (recv) | Svr_Damge.cpp (send) |
| `smTRANSCODE_RESISTANCE` | `0x50320A60` | Character/skill | C→S | `smTRANS_RESISTANCE` (`int Param`, `short Resistance[8]`, `int Absorb`) | netplay.cpp (send) | OnSever.cpp:25695 |

### 3.7 Items

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_PLAYITEM` | `0x48470050` | Item | S→C | `smTRANS_ITEMS` (state+Count + `TRANS_ITEM[16]`) | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_DELITEM` | `0x48470051` | Item | S→C | `smTRANS_ACITON_ITEM` (xyz pos) | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_PUTITEM` | `0x48470052` | Item | S→C | `TRANS_ITEMINFO` (`sITEMINFO` + xyz + `dwSeCode[4]`) — MUST be encrypted | netplay.cpp:2047 | OnSever.cpp:21326 |
| `smTRANSCODE_THROWITEM` | `0x48470053` | Item | C→S | `TRANS_ITEMINFO` — MUST be encrypted | — (send only) | OnSever.cpp:22856 |
| `smTRANSCODE_SAVETHROWITEM` | `0x48470055` | Item/data | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:23139 |
| `smTRANSCODE_SAVETHROWMONEY` | `0x48470056` | Item/data | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:23933 |
| `smTRANSCODE_SAVETHROWITEM2` | `0x48470057` | Item/data | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:23148 |
| `smTRANSCODE_SAVETHROWITEMS` | `0x48470058` | Item/data | C→S | `TRANS_THROW_ITEMS` (ThrowItemCount + `_TRANS_THROW_ITEM[32]`) | netplay.cpp (send) | OnSever.cpp:23925 |
| `smTRANSCODE_GETITEM` | `0x4847005A` | Item | C→S/→D | `smTRANS_COMMAND_EX` (EParam=item checksum) | netplay.cpp:2132 (also send) | OnSever.cpp:25071 |
| `smTRANSCODE_USEITEM_CODE` | `0x4847005B` | Item | C→S | `smTRANS_COMMAND_EX` | — (send only) | OnSever.cpp:25122 |
| `smTRANSCODE_CHECKITEM` | `0x50320300` | Item/anti-cheat | C→S | `TRANS_ITEM_CODE` (dwItemCode, dwHead, dwChkSum, dwTime) | netplay.cpp:3551 (also send) | OnSever.cpp:24904 |
| `smTRANSCODE_ERRORITEM` | `0x50320310` | Item/anti-cheat | S→C | `TRANS_ITEM_CODE` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_CLEARPOTION` | `0x50320320` | Item | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_INVEN_ERR_ITEM` | `0x48478910` | Item/anti-cheat | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25051 (send) |
| `smTRANSCODE_INVEN_ERR_MONEY` | `0x48478920` | Item/anti-cheat | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_INVEN_POSITION` | `0x48478930` | Item | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25179 |
| `smTRANSCODE_INVEN_POSITION2` | `0x48478931` | Item | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25179 (fall-through) |
| `smTRANSCODE_ITEM_EXPRESS` | `0x48478A80` | Item/social | C→S | `TRANS_POST_ITEM` | netplay.cpp (send) | OnSever.cpp:25501 |
| `smTRANSCODE_ITEMDOC` | `0x50326008` | Item | C→S | `TRANS_CHATMESSAGE` (szMessage=document text) | netplay.cpp (send) | OnSever.cpp:25563 |
| `smTRANSCODE_SET_ITEMCOPYLIST` | `0x48470034` | Item/anti-cheat | S→D | `smTRANS_COMMAND` | — | OnSever.cpp (send to DataServer) |

### 3.8 Item Effects / Visual

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_EFFECT_ITEM` | `0x48478000` | Effect | S→C | `smEFFECT_ITEM` (dwItemCode, ColorBlink, sColors[4], DispEffect, BlinkScale) | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_EFFECT_WEAPON` | `0x48478002` | Effect | S→C | `smEFFECT_ITEM` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_EFFECT_STUN` | `0x48478004` | Effect | S→C | `smEFFECT_ITEM` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_EFFECT_CURSE` | `0x48478006` | Effect | S→C | `smEFFECT_ITEM` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_EFFECT_CURSE_LAZY` | `0x48478007` | Effect | S→C | `smEFFECT_ITEM` | ActorPlayReceive.cpp (recv) | ActorPlaySend.cpp (send) |
| `smTRANSCODE_EFFECT_ICE` | `0x48478008` | Effect | S→C | `smEFFECT_ITEM` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_EFFECT_POISION` | `0x4847800A` | Effect | S→C | `smEFFECT_ITEM` (note: original typo preserved) | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_EFFECT_VANISH` | `0x4847800C` | Effect | S→C | `smEFFECT_ITEM` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_EFFECT_PERSHOP` | `0x4847800E` | Effect | S→C | `smEFFECT_ITEM` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_EFFECT_LOWPET` | `0x4847800F` | Effect | S→C | `smEFFECT_ITEM` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_EFFECT_CLANMGR` | `0x48479000` | Effect/clan | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_EFFECT_FORCEORB` | `0x48479010` | Effect/premium | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_EFFECT_CURSE_QUEST` | `0x48479011` | Effect/quest | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_EFFECT_BLESS_SCORE` | `0x48479012` | Effect/clan | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_EFFECT_KEEPSKILL` | `0x48479020` | Effect/skill | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_EFFECT_PCBANGPET` | `0x48478AE0` | Effect/premium | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_CONT_OBJSERIAL` | `0x48478010` | System | C→S | `smTRANS_COMMAND` (WParam=serial, LParam/SParam=reconnect key) | netplay.cpp `SendContinueServer` | OnSever.cpp (`rsReconnectMatches`) |
| `smTRANSCODE_RECONNECT_KEY` | `0x48479030` | System | S→C | `smTRANS_COMMAND` (WParam/LParam=key low/high) | netplay.cpp `StoreReconnectKey` | OnSever.cpp `rsIssueReconnectKey` |

### 3.9 Shop / Trade

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_SHOP_ITEMLIST` | `0x48470054` | Shop | S→C | `smTRANS_SELL_ITEM` (ItemKind, ItemCounter, Ext[4]) | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_SHOPTITEM` | `0x50320210` | Shop | C→S | `TRANS_BUY_SHOPITEM` (`sITEM` + ItemCount) | — (send only) | OnSever.cpp:24894 |
| `smTRANSCODE_SHOP_SELLITEM` | `0x50320212` | Shop | C→S | `smTRANS_COMMAND` (ItemKind, counter) | netplay.cpp (send) | OnSever.cpp:24899 |
| `smTRANSCODE_TRADEITEMS` | `0x48470041` | Trade | C↔S | `TRANS_TRADEITEMS` (dwSender, dwRecver, dwSum, 4000-byte TradeBuff) | netplay.cpp:2851 | OnSever.cpp:24557 |
| `smTRANSCODE_TRADE_REQUST` | `0x48470042` | Trade | C→S | `smTRANS_COMMAND` (WParam=target serial) | netplay.cpp (send) | OnSever.cpp:24588 |
| `smTRANSCODE_TRADE_ITEMKEY` | `0x48470043` | Trade | C→S | `TRANS_TRADE_ITEMKEY` — MUST be encrypted | — (send only) | OnSever.cpp:24566 |
| `smTRANSCODE_TRADE_READYITEM` | `0x48470044` | Trade | C→S | `TRANS_USINGITEM` — MUST be encrypted | — (send only) | OnSever.cpp:24577 |
| `smTRANSCODE_RECORD_TRADE` | `0x48480010` | Trade/data | S→C | `TRANS_RECORD_TRADE_ITEMS` | netplay.cpp (recv) | OnSever.cpp:25046 |
| `smTRANSCODE_PAYMENT_MONEY` | `0x4847005E` | Trade | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:25522 |
| `smTRANSCODE_OPEN_MYSHOP` | `0x48478A90` | Trade/myshop | C→S | `TRANS_CHATMESSAGE` (szMessage=shop name) | netplay.cpp (send) | OnSever.cpp:25571 |
| `smTRANSCODE_CALL_MYSHOP` | `0x48478AA0` | Trade/myshop | C↔S | `smTRANS_COMMAND` (WParam=shop owner serial) | netplay.cpp (recv) | OnSever.cpp:25579 |
| `smTRANSCODE_MYSHOP_ITEM` | `0x48478AB0` | Trade/myshop | S→C | `TRANS_TRADEITEMS` (shop item list) | netplay.cpp (recv) | OnSever.cpp:25589 |
| `smTRANSCODE_MYSHOP_MESSAGE` | `0x48478AC0` | Trade/myshop | S→C | `TRANS_CHATMESSAGE` | netplay.cpp (recv) | OnSever.cpp:25610 |
| `smTRANSCODE_MYSHOP_TRADE` | `0x48478AD0` | Trade/myshop | C↔S | `smTRANS_COMMAND_BUFF` (inner trade data) | netplay.cpp (recv) | OnSever.cpp:25597 |

### 3.10 Warehouse / NPC Storage

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_WAREHOUSE` | `0x48470047` | Warehouse | C↔S | `TRANS_WAREHOUSE` (dwChkSum, wVersion[2], money fields, DataSize, binary blob) | netplay.cpp:3152 | OnSever.cpp:24700 |
| `smTRANSCODE_OPEN_WAREHOUSE` | `0x48470048` | Warehouse | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:24720 |
| `smTRANSCODE_OPEN_MIXITEM` | `0x48470049` | NPC | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_OPEN_COLLECT` | `0x4847004A` | NPC | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_COLLECTMONEY` | `0x4847004B` | NPC | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:24726 |
| `smTRANSCODE_OPEN_AGING` | `0x4847004D` | NPC | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_OPEN_EVENTGIFT` | `0x4847004F` | NPC | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |

### 3.11 Crafting / Aging / Smelting / Manufacturing

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_CRAFTITEM` | `0x50320200` | Craft | C↔S | `TRANS_ITEMINFO_GROUP` / `TRANS_ITEMINFO_GROUP2` | netplay.cpp (send) | OnSever.cpp:24864 |
| `smTRANSCODE_AGINGITEM` | `0x50320202` | Craft | C↔S | `sAging_Recv` struct | netplay.cpp (send) | OnSever.cpp:24869 |
| `smTRANSCODE_AGING_UPGRADE` | `0x50320204` | Craft | C→S | `TRANS_ITEMINFO` | netplay.cpp (send) | OnSever.cpp:24874 |
| `smTRANSCODE_MAKE_LINKCORE` | `0x50320205` | Craft | C→S | `TRANS_ITEMINFO` | netplay.cpp (send) | OnSever.cpp:24879 |
| `smTRANSCODE_USE_LINKCORE` | `0x50320206` | Craft | C→S | `smTRANS_COMMAND_EX` | netplay.cpp (send) | OnSever.cpp:24884 |
| `smTRANSCODE_WINGITEM` | `0x50320208` | Craft | C↔S | `TRANS_ITEMINFO_GROUP` | netplay.cpp (send) | OnSever.cpp:24889 |
| `smTRANSCODE_OPEN_SMELTING` | `0x50325000` | Craft/NPC | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_SMELTINGITEM` | `0x50325001` | Craft | C↔S | `TRANS_ITEMINFO_GROUP2` | netplay.cpp (recv) | OnSever.cpp:25752 |
| `smTRANSCODE_OPEN_MANUFACTURE` | `0x50326000` | Craft/NPC | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_MANUFACTURE` | `0x50326001` | Craft | C↔S | `TRANS_ITEMINFO_GROUP` | netplay.cpp (recv) | OnSever.cpp:25756 |
| `smTRANSCODE_MANUFACTURE_WEIGHT_PRICE` | `0x50326002` | Craft | S→C | `smTRANS_COMMAND` (WParam=price, SParam=weight) | netplay.cpp (recv) | OnSever.cpp:25834 |
| `smTRANSCODE_GIFTBOX_MONEY` | `0x50326003` | Craft/event | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_MIXTURE_RESET_ITEM` | `0x50326006` | Craft | C↔S | `TRANS_ITEMINFO_GROUP2` | netplay.cpp (recv) | OnSever.cpp:25748 |
| `smTRANSCODE_OPEN_MIXTURE_RESET` | `0x484700A6` | Craft/NPC | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_ITEM_FORCEORB` | `0x50320214` | Craft/premium | S→C | `TRANS_ITEMINFO_GROUP2` | netplay.cpp (recv) | OnSever.cpp (send) |

### 3.12 Chat / Communication

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_CHATMESSAGE` | `0x48471001` | Social/chat | C↔S | `TRANS_CHATMESSAGE` (size, code, dwIP, dwObjectSerial, szMessage[256]) | netplay.cpp:1629 | OnSever.cpp:21100 |
| `smTRANSCODE_WHISPERMESSAGE` | `0x48471005` | Social/chat | S→C | `TRANS_CHATMESSAGE` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_PARTY_CHATMSG` | `0x48471015` | Social/party | C→S | `TRANS_CHATMESSAGE` | — (send only) | OnSever.cpp:21141 |
| `smTRANSCODE_COUPLERING` | `0x48471006` | Social | C↔S | `TRANS_CHATMESSAGE` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_MESSAGEBOX` | `0x48478100` | UI | S→C | `TRANS_CHATMESSAGE` (szMessage=dialog text) | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_NOTICE_BOX` | `0x50320A80` | UI | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_YAHOO_MOTION` | `0x50320E10` | Social | C→S | `smTRANS_COMMAND` (LParam=emote code) | netplay.cpp (send) | OnSever.cpp:25507 |
| `smTRANSCODE_COMIC_SKIN` | `0x50322070` | UI | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_MEDIA_NPC` | `0x4847005F` | NPC | S→C | `TRANS_CHATMESSAGE` (szMessage=video path) | netplay.cpp (recv) | Svr_Damge.cpp (send) |
| `smTRANSCODE_EXITINFO_URL` | `0x50320230` | UI | S→C | `TRANS_CHATMESSAGE` (szMessage=URL) | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_CHANGE_EVENT` | `0x50320F00` | UI/event | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |

### 3.13 Party

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_PARTY_UPDATE` | `0x484700A0` | Party | S→C | `TRANS_PARTY_USERS` (dwObjectSerial, PartyUserCount, `_PARTY_USER[6]`) | netplay.cpp:3032 | OnSever.cpp (send) |
| `smTRANSCODE_PARTY_REQUEST` | `0x484700A1` | Party | S→C | `smTRANS_CHAR_COMMAND` (szName=inviter) | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_PARTY_JOIN` | `0x484700A2` | Party | C→S | `smTRANS_COMMAND` (WParam=master serial) | netplay.cpp (send) | OnSever.cpp:24599 |
| `smTRANSCODE_PARTY_PLAYUPDATE` | `0x484700A3` | Party | C→S | `TRANS_PARTY_PLAYINFO` | netplay.cpp (send) | OnSever.cpp:24682 |
| `smTRANSCODE_PARTY_RELEASE` | `0x484700A4` | Party | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:24694 |
| `smTRANSCODE_PARTY_COMMAND` | `0x484700A5` | Party | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:24626 |
| `smTRANSCODE_PARTY_POTION` | `0x484700D0` | Party | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:24687 |

### 3.14 Clan

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_OPEN_CLANMENU` | `0x48478A00` | Clan | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_CLAN_SERVICE` | `0x50320C00` | Clan | C↔S | `smTRANS_CHAR_COMMAND` | netplay.cpp (send) | OnSever.cpp:25300 |
| `smTRANSCODE_CLAN_UPDATE` | `0x50320C10` | Clan | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:25310 |
| `smTRANSCODE_OPEN_STARPOINT` | `0x48478A10` | Clan/NPC | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | Svr_Damge.cpp (send) |
| `smTRANSCODE_STARPOINT` | `0x48478A12` | Clan | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:25512 |
| `smTRANSCODE_OPEN_GIVEMONEY` | `0x48478A14` | Clan/NPC | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | Svr_Damge.cpp (send) |
| `smTRANSCODE_GIVEMONEY` | `0x48478A16` | Clan | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:25527 |
| `smTRANSCODE_CLANMONEY` | `0x48478A18` | Clan | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:25517 |
| `smTRANSCODE_BLESSCASTLE_INFO` | `0x503220C0` | Clan/siege | C↔S | `smTRANS_BLESSCASTLE` | netplay.cpp:4014 | OnSever.cpp:25680 |
| `smTRANSCODE_BLESSCASTLE_TAX` | `0x503220D0` | Clan/siege | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:25685 |

### 3.15 NPC / Monster

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_WING_NPC` | `0x4847005D` | NPC | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | Svr_Damge.cpp (send) |
| `smTRANSCODE_COMMAND_USER` | `0x4847005C` | NPC/command | C↔S | `smTRANS_COMMAND_EX` (LParam=smCOMMNAD_USER_* code) | netplay.cpp (recv) | OnSever.cpp:25188 |

### 3.16 Quest

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_QUEST_COMMAND` | `0x50320220` | Quest | C→S | `TRANS_SEND_DATASERVER` (inner quest command) | netplay.cpp (send) | OnSever.cpp:25675 |
| `smTRANSCODE_QUEST_MESSAGE` | `0x50320D00` | Quest | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_CHANGEJOB5_QUEST` | `0x50320D10` | Quest | C→S | `TRANS_CHANGEJOB5_QUEST` (Message = action) | ChangeJob5QuestClient.cpp (send, data-server socket) | ChangeJob5QuestServer.cpp (`rsChangeJob5QuestRequest`) |
| `smTRANSCODE_CHANGEJOB5_QUEST_STATE` | `0x50320D20` | Quest | S→C | `TRANS_CHANGEJOB5_QUEST` (Message = event, full progress) | netplay.cpp → `ChangeJob5QuestReceive` | ChangeJob5QuestServer.cpp |
| `smTRANSCODE_ELITE_QUEST` | `0x50320D30` | Quest | C→S | `TRANS_ELITE_QUEST` (Message = action, Quest = quest id) | EliteQuestClient.cpp (send, data-server socket) | EliteQuestServer.cpp (`rsEliteQuestRequest`) |
| `smTRANSCODE_ELITE_QUEST_STATE` | `0x50320D40` | Quest | S→C | `TRANS_ELITE_QUEST` (Message = event, progress, completed log, experience) | netplay.cpp → `EliteQuestReceive` | EliteQuestServer.cpp |

### 3.17 Seal of Darkness (SoD)

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_SOD_RESULT` | `0x50320900` | SoD | S→C | `TRANS_SOD_RESULT` (dwGameCode, dwGameTime, `_SOD_RESULT[32]`) | netplay.cpp:3848 | OnSever.cpp:25230 |
| `smTRANSCODE_SOD_RESULT2` | `0x50320901` | SoD | S→C | `TRANS_SOD_RESULT` (real-time update) | netplay.cpp (recv) | OnSever.cpp:25240 |
| `smTRANSCODE_SOD_INFOMATION` | `0x503220B0` | SoD | S→C | `smTRANS_COMMAND_SOD` | netplay.cpp (recv) | OnSever.cpp (send) |

### 3.18 Premium Items / Boosters

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_FORCEORB_DATA` | `0x50320030` | Premium | S→C | `smTRANS_COMMAND` (LParam=orb code, WParam=time, SParam=damage) | netplay.cpp (recv) | OnSever.cpp:25626 |
| `smTRANSCODE_PRIMEITEM_DATA` | `0x50320031` | Premium | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25646 |
| `smTRANSCODE_PRIMEITEM_DATA2` | `0x50320032` | Premium | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25651 |
| `smTRANSCODE_PRIMEITEM_DATA3` | `0x50320033` | Premium | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25655 |
| `smTRANSCODE_BOOSTER_DATA` | `0x50320034` | Premium | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25631 |
| `smTRANSCODE_AGING_DATA` | `0x50320035` | Premium | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25636 |
| `smTRANSCODE_PRIMEITEM_DATA4` | `0x50320036` | Premium | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | — (CONFLICT — see §4) |
| `smTRANSCODE_SKILLDELAY_DATA` | `0x50320036` | Premium | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25642 (CONFLICT — see §4) |
| `smTRANSCODE_PREMIUMITEM_INIT` | `0x50326004` | Premium | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25765 |
| `smTRANSCODE_PCBANG_PET` | `0x484700B0` | Premium/pet | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25663 |
| `smTRANSCODE_PHENIX_PET` | `0x484700B1` | Premium/pet | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25667 |
| `smTRANSCODE_HELP_PET` | `0x484700B2` | Premium/pet | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25671 |

### 3.19 Server-to-Server Relay Wrappers

These arrive from the game server instructing the client to forward the inner `szBuff` payload to another server socket. Client dispatch at `src/network/dispatch/netplay.cpp:3308`.

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_SEND_DATASERVER` | `0x50320100` | S↔S relay | S→C→D | `TRANS_SEND_DATASERVER` (signed, see [server relays](packets-anticheat-control.md#16-server-relays-through-the-client)) | netplay.cpp | OnSever.cpp (send helper `rsSendDataServer`) |
| `smTRANSCODE_SEND_GAMESERVER` | `0x50320110` | S↔S relay | S→C→G | `TRANS_SEND_DATASERVER` (signed) | netplay.cpp | OnSever.cpp (send helper `rsSendGameServer`) |
| `smTRANSCODE_SEND_AREASERVER` | `0x50320120` | S↔S relay | S→C→A | `TRANS_SEND_DATASERVER` (signed) | netplay.cpp | OnSever.cpp (send helper `rsSendAreaServer`) |
| `smTRANSCODE_SEND_AGAME_SERVER` | `0x50320130` | S↔S relay | S→C→A+G | `TRANS_SEND_DATASERVER` (signed) | netplay.cpp | OnSever.cpp (send) |
| `smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA2` | `0x50320140` | S↔S relay | S→C→A+G | `TRANS_SEND_DATASERVER` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA3` | `0x50320150` | S↔S relay | S→C→A+G | `TRANS_SEND_DATASERVER` | netplay.cpp (recv) | OnSever.cpp (send) |
| `smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA4` | `0x50320160` | S↔S relay | S→C→A+G | `TRANS_SEND_DATASERVER` | netplay.cpp (recv) | OnSever.cpp (send) |

### 3.20 Anti-Cheat / Security

| Opcode name | Hex | Category | Direction | Payload struct | Client handler | Server handler |
|---|---|---|---|---|---|---|
| `smTRANSCODE_SET_BLACKLIST` | `0x48470033` | Anti-cheat | C→S/S→D | `smTRANS_COMMAND` (WParam=error code) | netplay.cpp (send) | OnSever.cpp:24371 |
| `smTRANSCODE_SET_BLACKLIST2` | `0x48478400` | Anti-cheat | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:24372 (fall-through) |
| `smTRANSCODE_SET_BLACKLIST3` | `0x48478500` | Anti-cheat | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:24373 (fall-through) |
| `smTRANSCODE_FINDCRACK` | `0x48470036` | Anti-cheat | C→S | `TRANS_FIND_CRACKER` (up to 64 name pairs) | netplay.cpp (send) | OnSever.cpp:24389 |
| `smTRANSCODE_FINDCRACK2` | `0x48470046` | Anti-cheat | C→S | `TRANS_FIND_CRACKER` | netplay.cpp (send) | OnSever.cpp:24406 |
| `smTRANSCODE_MODULE_WARNIG` | `0x48470037` | Anti-cheat | C→S | `smTRANS_COMMAND` (WParam=module code) | netplay.cpp (send) | OnSever.cpp:24422 |
| `smTRANSCODE_BAD_PLAYER` | `0x48478600` | Anti-cheat | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:24955 |
| `smTRANSCODE_HACKTRAP` | `0x50320A90` | Anti-cheat | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:25745 |
| `smTRANSCODE_CLIENT_ERROR` | `0x48478900` | Anti-cheat | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:25013 |
| `smTRANSCODE_WARNING_CLIENT` | `0x50322060` | Anti-cheat | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25420 |
| `smTRANSCODE_REC_ADMIN_COMMAND` | `0x50322090` | Anti-cheat/admin | C→S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:25544 |
| `smTRANSCODE_CHECK_EXPMONEY` | `0x50320010` | Anti-cheat | C→S | `TRANS_TOTAL_EXPMONEY` (64 bytes; `sSERVER_EXP` carries `std::int64_t InputExp/Total1/Total2`) | netplay.cpp:973 `SendTotalExpMoney()` (send) | OnSever.cpp:23647 → `rsCheckTotalExpMoney()` |
| `smTRANSCODE_CHECK_EXPDATA` | `0x50320020` | Anti-cheat | Game server → client → data server | `TRANS_CHECK_EXPDATA` (32 bytes: `ServerCode`, `dwCodeKey`, `std::uint64_t ExpCode`, `Protect`), carried inside `smTRANSCODE_SEND_DATASERVER` | netplay.cpp:3226 (generic `SEND_DATASERVER` relay; no own `case`) | OnSever.cpp:16275 `rsSendGameServerExp()` (send, game server); OnSever.cpp:23652 → `rsRecvGameServerExp()` (receive, data server) |
| `smTRANSCODE_NSPRITE` | `0x50320600` | Anti-cheat | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25193 |
| `smTRANSCODE_NPROTECT` | `0x50320700` | Anti-cheat | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | UNVERIFIED |
| `smTRANSCODE_GAMEGUARD_AUTH` | `0x50320710` | Anti-cheat | C↔S | `smTRANS_COMMAND_DWORD` (Auth_Value, Auth_Time, Auth_Count, Auth_Retry) | netplay.cpp (recv) | OnSever.cpp:25208 |
| `smTRANSCODE_XTRAP_PACKET` | `0x48470300` | Anti-cheat | C↔S | `smTRANS_XTRAP_ADDR` or `smTRANS_XTRAP_SECURITY` | netplay.cpp (recv) | OnSever.cpp:25821 |
| `smTRANSCODE_XIGNCODE_PACKET` | `0x48470400` | Anti-cheat | C↔S | `XIGNCODE_PACKET` (data[512]) | netplay.cpp (recv) | OnSever.cpp:25853 |
| `smTRANSCODE_XIGNCODE_START` | `0x48470500` | Anti-cheat | C↔S | `smTRANS_COMMAND` | netplay.cpp (send) | OnSever.cpp:25847 |
| `smTRANSCODE_PROCESS_TIMEMAX` | `0x50320500` | Anti-cheat | C→S | `smTRANS_COMMAND` (LParam=max tick ms) | — (send only) | OnSever.cpp:24921 |
| `smTRANSCODE_CHECK_ITEMMESH` | `0x50320330` | Anti-cheat | C→S | `smTRANS_COMMAND` | netplay.cpp (send, `#ifdef _CHECK_MESH`) | OnSever.cpp:25816 |
| `smTRANSCODE_USER_ID` | `0x50322100` | Anti-cheat/billing | C→S | `smTRANS_COMMAND` (SParam=user ID for play-time billing) | netplay.cpp (send) | OnSever.cpp:25740 |
| `smTRANSCODE_UPDATE_SERVER_PARAM` | `0x503220F0` | System | S→C | `smTRANS_COMMAND` | netplay.cpp (recv) | OnSever.cpp:25690 |
| `smTRANSCODE_PUBLIC_POLLING` | `0x50320A70` | Social | C→S | `smTRANS_COMMAND_POLLING` (bPolling[10]) | netplay.cpp (send) | OnSever.cpp:25710 |

---

## 4. Known Issues / Conflicts

### `smTRANSCODE_PRIMEITEM_DATA4` vs `smTRANSCODE_SKILLDELAY_DATA`

Both are defined as `0x50320036` in `src/network/protocol/smPacket.h`:

```c
// src/network/protocol/smPacket.h:270
#define smTRANSCODE_PRIMEITEM_DATA4     0x50320036   // (line 270)
// src/network/protocol/smPacket.h:279
#define smTRANSCODE_SKILLDELAY_DATA     0x50320036   // (line 279) SAME VALUE
```

`SKILLDELAY_DATA` is the later definition, so when both are used in the same compilation unit, `SKILLDELAY_DATA` wins (it overwrites the earlier `#define` if headers are re-included, but since C preprocessor defines are first-wins, `PRIMEITEM_DATA4` wins in practice). The `OnSever.cpp` server dispatch has `case smTRANSCODE_SKILLDELAY_DATA` at line 25642 (commented-out `PRIMEITEM_DATA4` at line 25663 comment). **In practice only one of these opcodes is functional at `0x50320036`.**

### `smTRANSCODE_ENCODE_PACKET` detection is prefix-only

The high 16 bits `0x8001` are matched via `(IPData[1] & 0xFFFF0000)` at `src/network/dispatch/netplay.cpp:1572`. The low 16 bits of the wrapper opcode carry the encrypted-packet sequence counter used for replay detection (`src/network/dispatch/netplay.cpp:1594`).

### Server-sent code modules are removed

`smTRANSCODE_DAMAGE_ENCODE_MEM`, `smTRANSCODE_DAMAGE_ENCODE_MEM2` and `smTRANSCODE_PACKET_DYNFUNC` (x86 encoder modules pushed by the server) no longer exist: executing code received from the network is a remote-code-execution risk and the 32-bit blobs cannot run in the 64-bit client. `ENCODE_PACKET2` (`0x9001`) is still recognised by the client dispatcher, which drops it. The client function-checksum opcodes (`FUNCTION_MEM`, `FUNCTION_MEM2`, `CLIENT_FUNCPOS`, `GETCLIENT_FUNCPOS`, `FUNCTON_RESULT`, `FUNCERROR`) do not exist either.

---

## 5. Opcodes That Are Send-Only (client side) with No Client `case`

These opcodes are constructed and sent by the client but the client never receives them (no `case` in `RecvMessage`). The server handles them:

`POSITION`, `GETRECORDDATA`, `GETPLAYERINFO`, `UPDATE_CINFO`, `SKIL_ATTACKDATA`, `SKIL_ATTACKUSER`, `THROWITEM`, `SAVETHROWITEM`, `SAVETHROWMONEY`, `SAVETHROWITEM2`, `SAVETHROWITEMS`, `TRADE_REQUST`, `TRADE_ITEMKEY`, `TRADE_READYITEM`, `PARTY_JOIN`, `PARTY_PLAYUPDATE`, `PARTY_RELEASE`, `PARTY_COMMAND`, `COLLECTMONEY`, `CRAFTITEM`, `AGINGITEM`, `AGING_UPGRADE`, `MAKE_LINKCORE`, `WINGITEM`, `SHOPTITEM`, `SHOP_SELLITEM`, `PROCESS_TIMEMAX`, `BAD_PLAYER` (S→C), `PROCESS_SKILL`, `PROCESS_SKILL2`, `CANCEL_SKILL` (also S→C), `UPDATEL_SKILL`, `CLAN_UPDATE`, `DEAD_USER`, `CHATMESSAGE` (C→S leg), `PARTY_CHATMSG`, `FINDCRACK`, `FINDCRACK2`, `MODULE_WARNIG`, `SET_BLACKLIST*`, `CHECKITEM`, `REC_DAMAGEDATA`, `RESISTANCE`, `HACKTRAP`, `CHECK_EXPMONEY`, `QUEST_COMMAND`, `YAHOO_MOTION`, `PAYMENT_MONEY`, `STARPOINT`, `GIVEMONEY`, `CLANMONEY`, `ITEM_EXPRESS`, `OPEN_MYSHOP`, `CLAN_SERVICE`, `PUBLIC_POLLING`, `BLESSCASTLE_TAX`, `USER_ID`, `PROCESSINFO`, `SMELTINGITEM`, `MANUFACTURE`, `MIXTURE_RESET_ITEM`, `ITEMDOC`.

---

## 6. Opcodes Received by Client Only (no C→S send path found)

These are sent by the server and received by the client via `RecvMessage`, with no corresponding client send path in the reviewed code:

`SYSTEM`, `RECORDDATA`, `FAILRECORDDATA`, `RECORDRESULT`, `ID_SETUSERINFO`, `VERSION`, `SET_OBJSERIAL`, `FAILCONNECT`, `CLOSECLIENT`, `SAVECLIENT`, `SERVER_INFO`, `PLAYDATA1`, `PLAYDATA2`, `PLAYDATA3`, `PLAYDATAGROUP`, `PLAY_COMMAND`, `WARPFIELD`, `PLAYERINFO` (recv leg), `PLAYERINFO_Q`, `ADDEXP`, `ADDEXP_PARTY`, `ATTACK_RESULT`, `DISP_DAMAGE`, `ATTACK_SLASH_LIST`, `FIX_ATTACK`, `DEAD_PLAYER`, `SKILL_MENU`, `HEALING`, `HOLYMIND`, `GRAND_HEALING`, `VAMPRIC_CUSPID`, `VAMPRIC_CUSPID_EX`, `MANA_RECHARGING`, `VIRTURAL_POTION`, `PLAYITEM`, `DELITEM`, `PUTITEM`, `ERRORITEM`, `CLEARPOTION`, `INVEN_ERR_ITEM`, `INVEN_ERR_MONEY`, `INVEN_POSITION`, `INVEN_POSITION2`, `SHOP_ITEMLIST`, `PARTY_UPDATE`, `PARTY_REQUEST`, `PARTY_POTION`, `OPEN_WAREHOUSE`, `OPEN_MIXITEM`, `OPEN_COLLECT`, `OPEN_AGING`, `OPEN_EVENTGIFT`, `OPEN_CLANMENU`, `OPEN_STARPOINT`, `OPEN_GIVEMONEY`, `EFFECT_*` (all), `MESSAGEBOX`, `NOTICE_BOX`, `BAD_PLAYER`, `WARNING_CLIENT`, `WARNING_SKILL`, `WARNING_BLINK_ATT`, `CHECKIP`, `LIMIT_DAMAGE`, `FORCEORB_DATA`, `PRIMEITEM_DATA*`, `BOOSTER_DATA`, `AGING_DATA`, `SKILLDELAY_DATA`, `PREMIUMITEM_INIT`, `PCBANG_PET`, `PHENIX_PET`, `HELP_PET`, `EFFECT_PCBANGPET`, `SOD_RESULT`, `SOD_RESULT2`, `SOD_INFOMATION`, `BLESSCASTLE_INFO` (S→C leg), `AREA_SERVER_MAP`, `SEND_DATASERVER*` (relay wrappers), `NSPRITE`, `GAMEGUARD_AUTH`, `SUCCESS_EVATION`, `QUEST_MESSAGE`, `CHANGE_EVENT`, `COMIC_SKIN`, `MEDIA_NPC`, `WING_NPC`, `MYSHOP_ITEM`, `MYSHOP_MESSAGE`, `MYSHOP_TRADE` (S→C leg), `CALL_MYSHOP` (S→C leg), `RECORD_TRADE`, `ITEM_FORCEORB`, `OPEN_SMELTING`, `OPEN_MANUFACTURE`, `MANUFACTURE_WEIGHT_PRICE`, `OPEN_MIXTURE_RESET`, `GIFTBOX_MONEY`, `UPDATE_SERVER_PARAM`, `CONT_OBJSERIAL`, `SOD_INFOMATION`, `EXITINFO_URL`.

---

## 7. Cross-References

| Document | What it adds |
|---|---|
| [protocol-packets.md](protocol-packets.md) | Full struct field tables for every major opcode; wire-format detail; encryption mechanism |
| [client-netplay.md](client-netplay.md) | `rsTRANS_SERVER::RecvMessage` architecture; socket topology; send helper functions |
| [server-architecture.md](server-architecture.md) | `RecvMessage` entry point (`OnSever.cpp:20927`); inter-server forwarding helpers; `rsPLAYINFO` lifecycle |
| `src/network/protocol/smPacket.h` | Canonical opcode definitions (lines 14–497); all `TRANS_*` structs; `smCHAR_INFO`; `rsPLAYINFO` |
| `src/network/dispatch/netplay.cpp` | Client dispatcher `rsTRANS_SERVER::RecvMessage` at line 1482; big `switch` starts at line 1627 |
| `src/server/OnSever.cpp` | Server dispatcher `RecvMessage` at line 20927; main `switch` body from ~line 21069 to ~25870 |
| `src/server/Svr_Damge.cpp` | Combat handlers `rsRecvAttackData` / `rsRecvAttackData_Old`; sends `ATTACK_RESULT`, `DISP_DAMAGE` |
| `src/persistence/characters/record.cpp` | Data-server-side `RECORDDATA` assembly and transmission |
| `src/network/transport/smwsock.cpp` | `EncodePacket`/`DecodePacket` (v1 XOR); `EncodePacket2`/`DecodePacket2` (v2, adds the socket's `bEncXor`/`bDecXor` byte) |
